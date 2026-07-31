#include "tiles3d/detail/Gltf.hpp"

#include <algorithm>
#include <cstdint>
#include <memory>
#include <optional>
#include <unordered_map>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <CesiumGltf/Model.h>
#include <CesiumGltf/Accessor.h>
#include <CesiumGltf/AccessorView.h>
#include <CesiumGltf/AccessorUtility.h>
#include <CesiumGltf/ExtensionKhrGaussianSplatting.h>

#include "core/Log.hpp"
#include "math/Color.hpp"

namespace tiles3d::gltf
{

namespace // anonymous
{

math::Aabb read_aabb(const CesiumGltf::Model& model,
	const CesiumGltf::MeshPrimitive& primitive)
{
	const auto it = primitive.attributes.find("POSITION");
	if (it == primitive.attributes.end())
	{
		return {};
	}

	const std::int32_t accessorIndex = it->second;
	if (accessorIndex < 0 ||
		accessorIndex >= static_cast<std::int32_t>(model.accessors.size()))
	{
		return {};
	}

	const CesiumGltf::Accessor& accessor = model.accessors[accessorIndex];
	if (accessor.min.size() < 3 || accessor.max.size() < 3)
	{
		return {};
	}

	return math::Aabb{
		glm::vec3(accessor.min[0], accessor.min[1], accessor.min[2]),
		glm::vec3(accessor.max[0], accessor.max[1], accessor.max[2]),
	};
}

engine::Points load_points(const CesiumGltf::Model& model,
	const CesiumGltf::MeshPrimitive& primitive)
{
	// TODO: better understand Gltf and cesium-native accessors.
	const CesiumGltf::PositionAccessorType positionView =
		CesiumGltf::getPositionAccessorView(model, primitive);
	const std::int64_t count = std::visit(
		[](const auto& view) -> std::int64_t { return view.size(); }, positionView);

	const CesiumGltf::ColorAccessorType colorView =
		CesiumGltf::getColorAccessorView(model, primitive, 0);

	// TODO: think about directly uploading the Gltf buffer data.
	engine::Points points;
	points.data.reserve(static_cast<std::size_t>(std::max<std::int64_t>(count, 0)));
	for (std::int64_t i = 0; i < count; i++)
	{
		const std::optional<glm::dvec3> position =
			std::visit(CesiumGltf::PositionFromAccessor{ i }, positionView);
		if (!position)
		{
			continue;
		}

		const std::optional<glm::dvec4> color =
			std::visit(CesiumGltf::ColorFromAccessor{ i }, colorView);
		const glm::vec4 rgba = color ? glm::vec4(*color) : glm::vec4(1.0f);

		points.data.push_back(engine::PointGpu{
			.position = glm::vec3(*position),
			.rgba = math::Color{ rgba.x, rgba.y, rgba.z, rgba.w }.pack(),
		});
	}

	return points;
}

engine::Gaussians load_gaussians(const CesiumGltf::Model& model,
	const CesiumGltf::MeshPrimitive& primitive)
{
	// After cesium-native decodes SPZ (GltfReaderOptions::decodeSpz, on by
	// default) every KHR_gaussian_splatting attribute is plain FLOAT. There is no
	// separate OPACITY accessor: COLOR_0 is a VEC4 whose rgb is the resolved
	// colour (0.5 + C0 * dc, already applied) and whose alpha is the opacity
	// (sigmoid, already applied).
	const CesiumGltf::PositionAccessorType positionView =
		CesiumGltf::getPositionAccessorView(model, primitive);
	const std::int64_t count = std::visit(
		[](const auto& view) -> std::int64_t { return view.size(); }, positionView);

	const auto attributeIndex = [&](const char* semantic)
		-> std::optional<std::int32_t>
	{
		const auto it = primitive.attributes.find(semantic);
		return it != primitive.attributes.end()
			? std::optional<std::int32_t>{ it->second }
			: std::nullopt;
	};

	const std::optional<std::int32_t> scaleIndex =
		attributeIndex("KHR_gaussian_splatting:SCALE");
	const std::optional<std::int32_t> rotationIndex =
		attributeIndex("KHR_gaussian_splatting:ROTATION");

	if (!scaleIndex || !rotationIndex)
	{
		OP_LOG_WARN("KHR_gaussian_splatting primitive missing a required "
			"attribute; skipping");
		return {};
	}

	// Scale is plain FLOAT VEC3 after decode. Rotation goes through cesium's
	// type-aware visitor (a glm::dquat in w, x, y, z order). Colour and opacity
	// both come from COLOR_0 (rgb resolved, alpha = opacity).
	const CesiumGltf::AccessorView<glm::vec3> scaleView(model, *scaleIndex);
	const CesiumGltf::QuaternionAccessorType rotationView =
		CesiumGltf::getQuaternionAccessorView(model, *rotationIndex);
	const CesiumGltf::ColorAccessorType colorView =
		CesiumGltf::getColorAccessorView(model, primitive, 0);

	if (scaleView.status() != CesiumGltf::AccessorViewStatus::Valid ||
		static_cast<std::int64_t>(scaleView.size()) < count)
	{
		OP_LOG_WARN("KHR_gaussian_splatting scale accessor invalid; skipping");
		return {};
	}

	engine::Gaussians gaussians;
	gaussians.data.reserve(static_cast<std::size_t>(std::max<std::int64_t>(count, 0)));
	for (std::int64_t i = 0; i < count; i++)
	{
		const std::optional<glm::dvec3> position =
			std::visit(CesiumGltf::PositionFromAccessor{ i }, positionView);
		if (!position)
		{
			continue;
		}

		const std::optional<glm::dquat> rotation =
			std::visit(CesiumGltf::QuaternionFromAccessor{ i }, rotationView);
		const std::optional<glm::dvec4> color =
			std::visit(CesiumGltf::ColorFromAccessor{ i }, colorView);

		const glm::vec4 rgba = color ? glm::vec4(*color) : glm::vec4(1.0f);
		const glm::quat rotationQuat = rotation
			? glm::quat(*rotation)
			: glm::quat(1.0f, 0.0f, 0.0f, 0.0f);

		gaussians.data.push_back(engine::GaussianGpu{
			.position = glm::vec3(*position),
			.scale = scaleView[i],
			.rotation = rotationQuat,
			.shDc = math::Color{ rgba.x, rgba.y, rgba.z, 1.0f }.pack(),
			.opacity = rgba.w,
		});
	}

	return gaussians;
}

std::optional<LoadedGltfPrimitive> load_primitive(
	const CesiumGltf::Model& model, const CesiumGltf::MeshPrimitive& primitive)
{
	LoadedGltfPrimitive loadedPrimitive{
		.aabb = read_aabb(model, primitive),
	};

	// Gaussian splats are POINTS primitives carrying KHR_gaussian_splatting,
	// so check the extension before the plain POINTS mode for point clouds.
	if (primitive.getExtension<CesiumGltf::ExtensionKhrGaussianSplatting>())
	{
		loadedPrimitive.content = load_gaussians(model, primitive);
	}
	else if (primitive.mode == CesiumGltf::MeshPrimitive::Mode::POINTS)
	{
		loadedPrimitive.content = load_points(model, primitive);
	}
	else
	{
		// Unsupported primitive modes (triangles, lines, ...) are common,
		// so skip them gracefully rather than asserting.
		OP_LOG_WARN("Gltf primitive with unsupported mode {}",
			static_cast<int>(primitive.mode));
		return std::nullopt;
	}

	return loadedPrimitive;
}

// Cache of loaded meshes, keyed by mesh index.
using LoadedGltfMeshCache = std::unordered_map<std::int32_t, LoadedGltfMesh>;

const LoadedGltfMesh& load_mesh(const CesiumGltf::Model& model,
	std::int32_t meshIndex, LoadedGltfMeshCache& cache)
{
	if (const auto it = cache.find(meshIndex); it != cache.end())
	{
		return it->second;
	}

	LoadedGltfMesh loadedMesh;
	for (const CesiumGltf::MeshPrimitive& primitive :
		model.meshes[meshIndex].primitives)
	{
		if (std::optional<LoadedGltfPrimitive> loaded =
			load_primitive(model, primitive))
		{
			loadedMesh.primitives.push_back(
				std::make_shared<LoadedGltfPrimitive>(std::move(*loaded)));
		}
	}

	return cache.emplace(meshIndex, std::move(loadedMesh)).first->second;
}

glm::dmat4 read_transform(const CesiumGltf::Node& node)
{
	const glm::dmat4 matrix = node.matrix.size() == 16
		? glm::make_mat4(node.matrix.data())
		: glm::dmat4{ 1.0 };

	glm::dmat4 trs{ 1.0 };
	if (node.translation.size() == 3)
	{
		trs = glm::translate(trs, glm::dvec3(
			node.translation[0], node.translation[1], node.translation[2]));
	}
	if (node.rotation.size() == 4)
	{
		// glTF quaternion order convention is scalar-last (x, y, z, w),
		// while glm::dquat ctor is scalar-first (w, x, y, z).
		trs *= glm::mat4_cast(glm::dquat(node.rotation[3],
			node.rotation[0], node.rotation[1], node.rotation[2]));
	}
	if (node.scale.size() == 3)
	{
		trs = glm::scale(trs, glm::dvec3(
			node.scale[0], node.scale[1], node.scale[2]));
	}

	return matrix * trs;
}

LoadedGltfNode load_node(const CesiumGltf::Model& model,
	std::int32_t nodeIndex, LoadedGltfMeshCache& cache)
{
	const CesiumGltf::Node& node = model.nodes[nodeIndex];

	LoadedGltfNode loadedNode;
	loadedNode.transform = read_transform(node);

	if (node.mesh >= 0 && node.mesh < static_cast<std::int32_t>(model.meshes.size()))
	{
		loadedNode.mesh = load_mesh(model, node.mesh, cache);
	}

	for (const std::int32_t childIndex : node.children)
	{
		if (childIndex >= 0 &&
			childIndex < static_cast<std::int32_t>(model.nodes.size()))
		{
			loadedNode.children.push_back(load_node(model, childIndex, cache));
		}
	}

	return loadedNode;
}

} // anonymous namespace

LoadedGltfModel load_model(const CesiumGltf::Model& model)
{
	LoadedGltfMeshCache cache;
	std::vector<LoadedGltfNode> loadedRootNodes;

	if (model.scenes.empty())
	{
		return {};
	}

	// Default scene, falling back to the first.
	const std::int32_t sceneIndex = (model.scene >= 0 &&
		model.scene < static_cast<std::int32_t>(model.scenes.size()))
		? model.scene
		: 0;

	for (const std::int32_t rootIndex : model.scenes[sceneIndex].nodes)
	{
		if (rootIndex >= 0 &&
			rootIndex < static_cast<std::int32_t>(model.nodes.size()))
		{
			loadedRootNodes.push_back(load_node(model, rootIndex, cache));
		}
	}

	return LoadedGltfModel{ .rootNodes = std::move(loadedRootNodes) };
}

} // namespace tiles3d::gltf