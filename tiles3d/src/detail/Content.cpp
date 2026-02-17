//// Tile Content Loading
////
//// Extracts renderable content from glTF models.
//// cesium-native converts 3D Tiles formats to glTF:
//// - .pnts -> glTF with POINTS primitive mode
//// - .b3dm/.i3dm -> glTF with TRIANGLES primitive mode (not yet supported)
////
//// Point clouds have:
//// - POSITION attribute (required): vec3 float positions
//// - COLOR_0 attribute (optional): vec3/vec4 ubyte or float colors
//
//#include "tiles3d/detail/Content.hpp"
//#include "tiles3d/detail/Gltf.hpp"
//
//#include <algorithm>
//
//#include <CesiumGltf/Model.h>
//#include <CesiumGltf/MeshPrimitive.h>
//#include <CesiumGltf/Accessor.h>
//#include <CesiumGltfContent/GltfUtilities.h>
//
//#include "core/Utils.hpp"
//#include "engine/Coordinates.hpp"
//
//namespace tiles3d
//{
//
//namespace // anonymous
//{
//
//// Check if primitive is a point cloud
//bool is_point_cloud(const CesiumGltf::MeshPrimitive& primitive)
//{
//    return
//        // Primitive is POINTS mode...
//        primitive.mode == CesiumGltf::MeshPrimitive::Mode::POINTS
//        // ... and has POSITION attribute.
//        && primitive.attributes.contains("POSITION");
//}
//
//// Extracts points from a POINTS mode glTF primitive.
//// Returns empty vector if primitive has invalid data.
//std::vector<engine::Point> extract_points(const CesiumGltf::Model& model,
//    const CesiumGltf::MeshPrimitive& primitive)
//{
//    std::vector<engine::Point> out;
//
//    // Get POSITION accessor
//    auto itPosition = primitive.attributes.find("POSITION");
//    if (itPosition == primitive.attributes.end())
//    {
//        return out;
//    }
//
//    const int32_t positionIndex = itPosition->second;
//    if (positionIndex < 0 ||
//        positionIndex >= static_cast<int32_t>(model.accessors.size()))
//    {
//        return out;
//    }
//
//    // Validate position accessor format (must be float vec3)
//    const auto& positionAccessor = model.accessors[positionIndex];
//    if (positionAccessor.componentType != CesiumGltf::Accessor::ComponentType::FLOAT ||
//        positionAccessor.type != CesiumGltf::Accessor::Type::VEC3)
//    {
//        return out;
//    }
//
//    // Get view into position buffer
//    auto positionView = gltf::accessor_view(model, positionIndex, sizeof(float) * 3);
//    if (!positionView)
//    {
//        return out;
//    }
//
//    // COLOR_0 attribute is optional
//    std::optional<gltf::AccessorView> colorView;
//    bool colorIsFloat = false;
//    bool colorHasAlpha = false;
//
//    auto itColor = primitive.attributes.find("COLOR_0");
//    if (itColor != primitive.attributes.end())
//    {
//        const int32_t colorIndex = itColor->second;
//        if (colorIndex >= 0 && colorIndex < static_cast<int32_t>(model.accessors.size()))
//        {
//            const auto& colorAccessor = model.accessors[colorIndex];
//
//            // Supported color formats: vec3/vec4, ubyte/float
//            const bool isVec3 = (colorAccessor.type == CesiumGltf::Accessor::Type::VEC3);
//            const bool isVec4 = (colorAccessor.type == CesiumGltf::Accessor::Type::VEC4);
//            const bool isUbyte = (colorAccessor.componentType == CesiumGltf::Accessor::ComponentType::UNSIGNED_BYTE);
//            const bool isFloat = (colorAccessor.componentType == CesiumGltf::Accessor::ComponentType::FLOAT);
//
//            if ((isVec3 || isVec4) && (isUbyte || isFloat))
//            {
//                colorHasAlpha = isVec4;
//                colorIsFloat = isFloat;
//
//                const size_t componentSize = isFloat ? sizeof(float) : sizeof(uint8_t);
//                const size_t numComponents = isVec4 ? 4 : 3;
//
//                colorView = gltf::accessor_view(model, colorIndex, componentSize * numComponents);
//            }
//        }
//    }
//
//    // Extract points
//    out.reserve(positionView->count);
//
//    for (size_t i = 0; i < positionView->count; ++i)
//    {
//        const float* p = reinterpret_cast<const float*>(
//            positionView->data + i * positionView->stride);
//
//        engine::Point pt;
//        pt.position = glm::vec3(p[0], p[1], p[2]);
//
//        if (colorView)
//        {
//            const std::byte* c = colorView->data + i * colorView->stride;
//            uint8_t r, g, b, a;
//
//            if (colorIsFloat)
//            {
//                // Float colors are 0.0-1.0, convert to 0-255
//                const float* cf = reinterpret_cast<const float*>(c);
//                r = static_cast<uint8_t>(std::clamp(cf[0], 0.0f, 1.0f) * 255.0f);
//                g = static_cast<uint8_t>(std::clamp(cf[1], 0.0f, 1.0f) * 255.0f);
//                b = static_cast<uint8_t>(std::clamp(cf[2], 0.0f, 1.0f) * 255.0f);
//                a = colorHasAlpha
//                    ? static_cast<uint8_t>(std::clamp(cf[3], 0.0f, 1.0f) * 255.0f)
//                    : 255;
//            }
//            else
//            {
//                // Ubyte colors are already 0-255
//                const uint8_t* cu = reinterpret_cast<const uint8_t*>(c);
//                r = cu[0];
//                g = cu[1];
//                b = cu[2];
//                a = colorHasAlpha ? cu[3] : 255;
//            }
//
//            pt.rgba8 = core::pack_rgba8(r, g, b, a);
//        }
//        else
//        {
//            // No color data - default to white
//            pt.rgba8 = 0xFFFFFFFF;
//        }
//
//        out.push_back(pt);
//    }
//
//    return out;
//}
//
//} // anonymous namespace
//
//namespace content
//{
//
//std::vector<PrimitiveRenderData> load(const CesiumGltf::Model& model, const glm::dmat4& tileTransform)
//{
//    std::vector<PrimitiveRenderData> out;
//
//    // TODO: understand better CESIUM_RTC extension and
//    // how it is applied here.
//    glm::dmat4 rootTransform = CesiumGltfContent::GltfUtilities::
//        applyRtcCenter(model, tileTransform);
//
//    rootTransform = CesiumGltfContent::GltfUtilities::
//        applyGltfUpAxisTransform(model, rootTransform);
//
//    gltf::traverse_primitives(model,
//        [&](const CesiumGltf::MeshPrimitive& primitive, const glm::dmat4& nodeMatrix)
//        {
//            if (is_point_cloud(primitive))
//            {
//                auto points = extract_points(model, primitive);
//                if (!points.empty())
//                {
//                    using namespace engine::coords;
//
//                    // fullTransform (Z-up ECEF) = rootTransform * nodeTransform
//                    glm::dmat4 worldZUp = rootTransform * nodeMatrix;
//
//                    // Convert to Y-up for our engine.
//                    glm::dmat4 worldYUp = Z_UP_TO_Y_UP * worldZUp;
//
//                    out.push_back({ worldYUp, std::move(points) });
//                }
//            }
//        }
//    );
//
//    return out;
//}
//
//} // namespace content
//
//} // namespace tiles3d
