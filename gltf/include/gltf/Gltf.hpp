#pragma once

#include <cstddef>
#include <optional>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "math/Aabb.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/GaussianSplatPlugin.hpp"

// Forward declare, so cesium-native libraries stay out of the header.
namespace CesiumGltf
{

struct Model;
struct MeshPrimitive;

} // namespace CesiumGltf

namespace gltf
{

// TODO: could be nested as LoadedGltfPrimitive::Content.
// However across the codebase we rarely nest structs.
// Think about this convention.
using LoadedGltfContent = std::variant<
	engine::Points,
	std::pair<engine::Gaussians, std::optional<engine::SphericalHarmonics>>
>;

struct LoadedGltfPrimitive
{
	LoadedGltfContent content;
	math::Aabb<float> aabb;
};

struct LoadedGltfMesh
{
	std::vector<LoadedGltfPrimitive> primitives;
};

struct LoadedGltfNode
{
	glm::dmat4 localToParent;
	std::vector<LoadedGltfNode> children;
	std::optional<LoadedGltfMesh> mesh;
};

struct LoadedGltfModel
{
	std::vector<LoadedGltfNode> rootNodes;
};

// Converts a glTF model into its loaded root-node forest.
LoadedGltfModel load_model(const CesiumGltf::Model& model);

// Reads a glTF (as binary .glb, or .gltf with embedded data) and converts it.
// Returns nullopt if it can't be read; the reasons are logged.
std::optional<LoadedGltfModel> read_model(std::span<const std::byte> bytes);

// Creates the model's entities and returns their root, which converts from
// glTF's Y-up to Outpoint's Z-up. Each primitive becomes a child of the root
// with its node's transform, so nodes themselves don't become entities.
// Point clouds and Gaussian splats are drawn only if their plugins are added.
entt::entity spawn(entt::registry& registry, LoadedGltfModel model);

} // namespace gltf