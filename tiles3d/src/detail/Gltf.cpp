#include "tiles3d/detail/Gltf.hpp"

#include <algorithm>
#include <cmath>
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

#include "core/Log.hpp"

namespace tiles3d::gltf
{

namespace // anonymous
{

uint32_t pack_rgba8(const glm::vec4& color)
{
	const auto to8 = [](float v) -> uint32_t
	{
		return static_cast<uint32_t>(
			std::lround(glm::clamp(v, 0.0f, 1.0f) * 255.0f));
	};

	const uint32_t r = to8(color.x);
	const uint32_t g = to8(color.y);
	const uint32_t b = to8(color.z);
	const uint32_t a = to8(color.w);

	return r | (g << 8) | (b << 16) | (a << 24);
}

math::Aabb read_aabb(const CesiumGltf::Model& model,
	const CesiumGltf::MeshPrimitive& primitive)
{
	const auto it = primitive.attributes.find("POSITION");
	if (it == primitive.attributes.end())
	{
		return {};
	}

	const int32_t accessorIndex = it->second;
	if (accessorIndex < 0 ||
		accessorIndex >= static_cast<int32_t>(model.accessors.size()))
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
	const int64_t count = std::visit(
		[](const auto& view) -> int64_t { return view.size(); }, positionView);

	const CesiumGltf::ColorAccessorType colorView =
		CesiumGltf::getColorAccessorView(model, primitive, 0);

	// TODO: think about directly uploading the Gltf buffer data.
	engine::Points points;
	points.data.reserve(static_cast<size_t>(std::max<int64_t>(count, 0)));
	for (int64_t i = 0; i < count; i++)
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

		points.data.push_back(engine::Point{
			.position = glm::vec3(*position),
			.rgba8 = pack_rgba8(rgba),
		});
	}

	return points;
}

std::optional<LoadedGltfPrimitive> load_primitive(
	const CesiumGltf::Model& model, const CesiumGltf::MeshPrimitive& primitive)
{
	// TODO: check the KHR_gaussian_splatting extension for gaussian splats.
	if (primitive.mode == CesiumGltf::MeshPrimitive::Mode::POINTS)
	{
		return LoadedGltfPrimitive{
			.aabb = read_aabb(model, primitive),
			.content = load_points(model, primitive),
		};
	}

	// Unsupported primitive modes (triangles, lines, ...) are common,
	// so skip them gracefully rather than asserting.
	OP_LOG_WARN("Gltf primitive with unsupported mode {}",
		static_cast<int>(primitive.mode));
	return std::nullopt;
}

// Cache of loaded meshes, keyed by mesh index.
using LoadedGltfMeshCache = std::unordered_map<int32_t, LoadedGltfMesh>;

const LoadedGltfMesh& load_mesh(const CesiumGltf::Model& model,
	int32_t meshIndex, LoadedGltfMeshCache& cache)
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
	int32_t nodeIndex, LoadedGltfMeshCache& cache)
{
	const CesiumGltf::Node& node = model.nodes[nodeIndex];

	LoadedGltfNode loadedNode;
	loadedNode.transform = read_transform(node);

	if (node.mesh >= 0 && node.mesh < static_cast<int32_t>(model.meshes.size()))
	{
		loadedNode.mesh = load_mesh(model, node.mesh, cache);
	}

	for (const int32_t childIndex : node.children)
	{
		if (childIndex >= 0 &&
			childIndex < static_cast<int32_t>(model.nodes.size()))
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
	const int32_t sceneIndex = (model.scene >= 0 &&
		model.scene < static_cast<int32_t>(model.scenes.size()))
		? model.scene
		: 0;

	for (const int32_t rootIndex : model.scenes[sceneIndex].nodes)
	{
		if (rootIndex >= 0 &&
			rootIndex < static_cast<int32_t>(model.nodes.size()))
		{
			loadedRootNodes.push_back(load_node(model, rootIndex, cache));
		}
	}

	return LoadedGltfModel{ .rootNodes = std::move(loadedRootNodes) };
}

} // namespace tiles3d::gltf