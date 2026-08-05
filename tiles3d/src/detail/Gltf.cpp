#include "tiles3d/detail/Gltf.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <ranges>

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

double normalized_scale(const std::int32_t componentType)
{
	switch (componentType)
	{
	case CesiumGltf::Accessor::ComponentType::BYTE:
		return 1.0 / 127.0;
	case CesiumGltf::Accessor::ComponentType::UNSIGNED_BYTE:
		return 1.0 / 255.0;
	case CesiumGltf::Accessor::ComponentType::SHORT:
		return 1.0 / 32767.0;
	case CesiumGltf::Accessor::ComponentType::UNSIGNED_SHORT:
		return 1.0 / 65535.0;
	default:
		// FLOAT and UNSIGNED_INT are not allowed to be normalized.
		return 1.0;
	}
}

std::optional<math::Aabb<float>> read_aabb(const CesiumGltf::Model& model,
	const CesiumGltf::MeshPrimitive& primitive)
{
	const auto positionAttribute = primitive.attributes.find("POSITION");
	if (positionAttribute == primitive.attributes.end())
	{
		return std::nullopt;
	}

	const std::int32_t accessorIndex = positionAttribute->second;
	if (accessorIndex < 0 ||
		accessorIndex >= static_cast<std::int32_t>(model.accessors.size()))
	{
		return std::nullopt;
	}

	const CesiumGltf::Accessor& accessor = model.accessors[accessorIndex];
	if (accessor.min.size() < 3 || accessor.max.size() < 3)
	{
		return std::nullopt;
	}

	const double scale = accessor.normalized
		? normalized_scale(accessor.componentType)
		: 1.0;

	return math::Aabb<float>::fromMinMax(
		glm::vec3(glm::dvec3(accessor.min[0], accessor.min[1],
			accessor.min[2]) * scale),
		glm::vec3(glm::dvec3(accessor.max[0], accessor.max[1],
			accessor.max[2]) * scale));
}

std::optional<LoadedGltfPrimitive> load_point_cloud(
	const CesiumGltf::Model& model, const CesiumGltf::MeshPrimitive& primitive)
{
	// TODO: better understand Gltf and cesium-native accessors.
	const CesiumGltf::PositionAccessorType positionView =
		CesiumGltf::getPositionAccessorView(model, primitive);
	const std::int64_t count = std::visit(
		[](const auto& view) -> std::int64_t
		{
			return view.size();
		}, positionView);

	const CesiumGltf::ColorAccessorType colorView =
		CesiumGltf::getColorAccessorView(model, primitive, 0);

	// TODO: think about directly uploading the Gltf buffer data.
	engine::Points points;
	points.data.reserve(
		static_cast<std::size_t>(std::max<std::int64_t>(count, 0)));
	for (std::int64_t i = 0; i < count; i++)
	{
		const std::optional<glm::dvec3> position =
			std::visit(CesiumGltf::PositionFromAccessor{ i }, positionView);
		if (!position)
		{
			continue;
		}

		const std::optional<glm::dvec4> sampled =
			std::visit(CesiumGltf::ColorFromAccessor{ i }, colorView);
		const glm::vec4 color = sampled ? glm::vec4(*sampled) : glm::vec4(1.0f);

		points.data.push_back(engine::PointGpu{
			.position = glm::vec3(*position),
			.packedColor = math::Color{ color.x, color.y, color.z, color.w }.pack(),
		});
	}

	const std::optional<math::Aabb<float>> aabb = read_aabb(model, primitive);
	if (!aabb)
	{
		return std::nullopt;
	}

	return LoadedGltfPrimitive{ .content = std::move(points), .aabb = *aabb };
}

// TODO: rework this function.
std::optional<LoadedGltfPrimitive> load_gaussian_splat(
	const CesiumGltf::Model& model, const CesiumGltf::MeshPrimitive& primitive)
{
	const CesiumGltf::PositionAccessorType positionView =
		CesiumGltf::getPositionAccessorView(model, primitive);
	const std::int64_t count = std::visit(
		[](const auto& view) -> std::int64_t
		{
			return view.size();
		}, positionView);

	const auto attributeIndex =
		[&](const char* semantic) -> std::optional<std::int32_t>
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
			"attribute, skipping this primitive");
		return std::nullopt;
	}
	
	const CesiumGltf::AccessorView<glm::vec3> scaleView(model, *scaleIndex);
	const CesiumGltf::QuaternionAccessorType rotationView =
		CesiumGltf::getQuaternionAccessorView(model, *rotationIndex);
	const CesiumGltf::ColorAccessorType colorView =
		CesiumGltf::getColorAccessorView(model, primitive, 0);

	if (scaleView.status() != CesiumGltf::AccessorViewStatus::Valid ||
		static_cast<std::int64_t>(scaleView.size()) < count)
	{
		OP_LOG_WARN("KHR_gaussian_splatting scale accessor invalid"
			  ", skipping this primitive");
		return std::nullopt;
	}

	engine::Gaussians gaussians;
	gaussians.data.reserve(
		static_cast<std::size_t>(std::max<std::int64_t>(count, 0)));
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
		const std::optional<glm::dvec4> sampled =
			std::visit(CesiumGltf::ColorFromAccessor{ i }, colorView);

		const glm::vec4 color = sampled ? glm::vec4(*sampled) : glm::vec4(1.0f);
		const glm::quat rotationQuat = rotation
			? glm::quat(*rotation)
			: glm::quat(1.0f, 0.0f, 0.0f, 0.0f);

		gaussians.data.push_back(engine::GaussianGpu{
			.position = glm::vec3(*position),
			.scale = scaleView[i],
			.rotation = rotationQuat,
			.packedShDc = math::Color{ color.x, color.y, color.z, 1.0f }.pack(),
			.opacity = color.w,
		});
	}

	// TODO: use read_aabb once the datasets are fixed.
	// Actually check if min and max POSITON accessors are even
	// really meant to be written in the Gaussian splat primitive.
	// I think it should be required by the GlTF standard?
	// Measured on an Cesium Ion SPZ tileset: the POSITION accessor always
	// claims min (-1, -1, -1) max (1, 1, 1).
	// const std::optional<math::Aabb<float>> aabb =
	//	  read_aabb(model, primitive);
	const std::optional<math::Aabb<float>> aabb =
		math::Aabb<float>::fromPoints(gaussians.data |
			std::views::transform(&engine::GaussianGpu::position));
	if (!aabb)
	{
		return std::nullopt; // no splats decoded, nothing to bound
	}

	return LoadedGltfPrimitive{ .content = std::move(gaussians),
		.aabb = *aabb };
}

std::optional<LoadedGltfPrimitive> load_primitive(
	const CesiumGltf::Model& model, const CesiumGltf::MeshPrimitive& primitive)
{
	if (primitive.mode == CesiumGltf::MeshPrimitive::Mode::POINTS)
	{
		if (primitive.getExtension<CesiumGltf::ExtensionKhrGaussianSplatting>())
		{
			return load_gaussian_splat(model, primitive);
		}
		else
		{
			return load_point_cloud(model, primitive);
		}
	}

	// Unsupported primitive modes (triangles, lines, ...) are common,
	// so skip them gracefully rather than asserting.
	OP_LOG_WARN("Gltf primitive with unsupported mode {}",
		static_cast<int>(primitive.mode));

	return std::nullopt;
}

LoadedGltfMesh load_mesh(const CesiumGltf::Model& model,
	const std::int32_t meshIndex)
{
	LoadedGltfMesh loadedMesh;
	for (const CesiumGltf::MeshPrimitive& primitive :
		model.meshes[meshIndex].primitives)
	{
		if (std::optional<LoadedGltfPrimitive> loaded =
			load_primitive(model, primitive))
		{
			loadedMesh.primitives.push_back(std::move(*loaded));
		}
	}

	return loadedMesh;
}

glm::dmat4 read_local_to_parent(const CesiumGltf::Node& node)
{
	const glm::dmat4 matrix = node.matrix.size() == 16
		? glm::make_mat4(node.matrix.data())
		: glm::dmat4{ 1.0 };

	glm::dmat4 localToParent{ 1.0 };
	if (node.translation.size() == 3)
	{
		localToParent = glm::translate(localToParent, glm::dvec3(
			node.translation[0], node.translation[1], node.translation[2]));
	}
	if (node.rotation.size() == 4)
	{
		// glTF quaternion order convention is scalar-last (x, y, z, w),
		// while glm::dquat ctor is scalar-first (w, x, y, z).
		localToParent *= glm::mat4_cast(glm::dquat(node.rotation[3],
			node.rotation[0], node.rotation[1], node.rotation[2]));
	}
	if (node.scale.size() == 3)
	{
		localToParent = glm::scale(localToParent, glm::dvec3(
			node.scale[0], node.scale[1], node.scale[2]));
	}

	return matrix * localToParent;
}

LoadedGltfNode load_node(const CesiumGltf::Model& model,
	const std::int32_t nodeIndex)
{
	const CesiumGltf::Node& node = model.nodes[nodeIndex];

	LoadedGltfNode loadedNode;
	loadedNode.localToParent = read_local_to_parent(node);

	if (node.mesh >= 0 &&
		node.mesh < static_cast<std::int32_t>(model.meshes.size()))
	{
		loadedNode.mesh = load_mesh(model, node.mesh);
	}

	for (const std::int32_t childIndex : node.children)
	{
		if (childIndex >= 0 &&
			childIndex < static_cast<std::int32_t>(model.nodes.size()))
		{
			loadedNode.children.push_back(load_node(model, childIndex));
		}
	}

	return loadedNode;
}

} // anonymous namespace

LoadedGltfModel load_model(const CesiumGltf::Model& model)
{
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
			loadedRootNodes.push_back(load_node(model, rootIndex));
		}
	}

	return LoadedGltfModel{ .rootNodes = std::move(loadedRootNodes) };
}

} // namespace tiles3d::gltf