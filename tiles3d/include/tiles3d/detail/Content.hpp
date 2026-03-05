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

#include <vector>
#include <variant>

#include <glm/glm.hpp>

#include "engine/PointCloudPlugin.hpp"

namespace CesiumGltf
{

struct Model;

} // namespace CesiumGltf

namespace tiles3d
{

// Variant of supported primitive content types.
using PrimitiveContent = std::variant<std::vector<engine::Point>>;

// Result of loading a single primitive from glTF.
struct Primitive
{
	glm::dmat4 localToTilesetMatrix{ 1.0 };
	PrimitiveContent content;
};

namespace content
{

// Loads all supported primitives from a glTF model.
// jsonMatrixZUp: the tile's ECEF transform from tileset.json.
std::vector<Primitive> load(const CesiumGltf::Model& model,
	const glm::dmat4& jsonMatrixZUp);

} // namespace content

} // namespace tiles3d
