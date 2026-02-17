//#pragma once
//
//// Tile Content Loading
////
//// Unified loading for different 3D Tiles content types.
//// Currently supports:
//// - Point clouds (.pnts converted to glTF by cesium-native)
////
//// Future:
//// - Gaussian splats (custom glTF attributes)
//// - Meshes (standard glTF triangles)
//
//#include <vector>
//#include <variant>
//
//#include <glm/glm.hpp>
//
//#include "engine/GpuTypes.hpp"
//
//namespace CesiumGltf
//{
//
//struct Model;
//
//} // namespace CesiumGltf
//
//namespace tiles3d
//{
//
//// Variant of supported primitive content types.
//using PrimitiveContent = std::variant<
//    std::vector<engine::Point> // point cloud
//    // std::vector<engine::Splat>  // TODO: gaussian splat
//>;
//
//// Result of loading a single primitive from glTF.
//// One entity will be created per PrimitiveRenderData.
//struct PrimitiveRenderData
//{
//    glm::dmat4 worldMatrix{1.0};
//    PrimitiveContent content;
//};
//
//namespace content
//{
//
//// Loads all supported primitives from a glTF model.
//// jsonMatrixZUp: the tile's ECEF transform from tileset.json.
//std::vector<PrimitiveRenderData> load(const CesiumGltf::Model& model,
//    const glm::dmat4& jsonMatrixZUp);
//
//} // namespace content
//
//} // namespace tiles3d
