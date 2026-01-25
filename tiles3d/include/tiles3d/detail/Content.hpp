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

#include "engine/primitives/Point.hpp"

namespace CesiumGltf
{

struct Model;

} // namespace CesiumGltf

namespace tiles3d
{

// Variant of possible primitive content types.
// Each type represents extracted GPU-ready data.
using PrimitiveContent = std::variant<
    std::vector<engine::Point>     // Point cloud
    // std::vector<engine::Splat>  // Gaussian splat (future)
>;

// Result of loading a single primitive from glTF.
// One entity will be created per LoadedPrimitive.
struct LoadedPrimitive
{
    glm::dmat4 transform{1.0};
    PrimitiveContent content;
};

namespace content
{

// Loads all supported primitives from a glTF model.
// Returns one LoadedPrimitive per primitive that contains supported content.
// Primitives with unsupported types (e.g. triangle meshes) are skipped.
// tileTransform: the tile's ECEF transform from tileset.json (combined with node transform)
std::vector<LoadedPrimitive> load(const CesiumGltf::Model& model, const glm::dmat4& tileTransform);

} // namespace content

} // namespace tiles3d
