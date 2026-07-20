#pragma once

#include <memory>
#include <optional>
#include <variant>
#include <vector>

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

namespace tiles3d
{

// TODO: could be nested as LoadedGltfPrimitive::Content.
// However across the codebase we rarely nest structs.
// Think about this convention.
using LoadedGltfContent = std::variant<engine::Points, engine::Gaussians>;

struct LoadedGltfPrimitive
{
	math::Aabb aabb;
	LoadedGltfContent content;
};

struct LoadedGltfMesh
{
	std::vector<std::shared_ptr<LoadedGltfPrimitive>> primitives;
};

struct LoadedGltfNode
{
	glm::dmat4 transform;
	std::vector<LoadedGltfNode> children;
	std::optional<LoadedGltfMesh> mesh;
};

struct LoadedGltfModel
{
	std::vector<LoadedGltfNode> rootNodes;
};

namespace gltf
{

// Converts a glTF model into its loaded root-node forest.
LoadedGltfModel load_model(const CesiumGltf::Model& model);

} // namespace gltf

} // namespace tiles3d