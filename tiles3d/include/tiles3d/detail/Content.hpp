#pragma once

// Tile Content Loading
//
// Unified loading for different 3D Tiles content types.
// Currently supports:
// - Point clouds (.pnts converted to glTF by cesium-native)
//
// Future:
// - Gaussian splats (custom glTF attributes)
// - Meshes (standard glTF triangles)

 #include <variant>
#include <vector>

#include <glm/glm.hpp>

#include "engine/PointCloudPlugin.hpp"

namespace CesiumGltf
{

struct Model;

} // namespace CesiumGltf

namespace tiles3d::detail
{

// Variant of supported primitive content types.
// Add std::vector<engine::GaussianSplat> here when splats land.
using TileContent = std::variant<std::vector<engine::Point>>;

// A single decoded primitive: CPU content + its transform relative to the
// tileset (already converted to the engine's Y-up convention).
struct Primitive
{
	glm::dmat4 localToTilesetMatrix{ 1.0 };
	TileContent content;
};

namespace content
{

// Decodes all supported primitives from a glTF model.
// tileTransform: the tile's ECEF (Z-up) transform from tileset.json.
std::vector<Primitive> load(const CesiumGltf::Model& model,
	const glm::dmat4& tileTransform);

} // namespace content

} // namespace tiles3d::detail
