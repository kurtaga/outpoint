#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI

#include "tiles3d/PrepareResources.hpp"

#include <vector>
#include <algorithm>

#include <glm/glm.hpp>
#include <CesiumAsync/AsyncSystem.h>
#include <CesiumGltf/Model.h>
#include <CesiumGltf/MeshPrimitive.h>
#include <CesiumGltf/Accessor.h>
#include <Cesium3DTilesSelection/Tile.h>

#include "renderer/Device.hpp"
#include "ecs/World.hpp"
#include "engine/Factory.hpp"

namespace tiles3d
{

// Not supported.
PrepareResources::PrepareResources(renderer::Device& device, ecs::World& world)
    : device_(&device), world_(&world)
{
}

// Not supported.
void* PrepareResources::prepareRasterInLoadThread(
    CesiumGltf::ImageAsset& /*image*/,
    const std::any& /*rendererOptions*/)
{
    return nullptr;
}

// Not supported.
void* PrepareResources::prepareRasterInMainThread(
    CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
    void* /*pLoadThreadResult*/)
{
    return nullptr;
}

// Not supported.
void PrepareResources::freeRaster(
    const CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
    void* /*pLoadThreadResult*/,
    void* /*pMainThreadResult*/) noexcept
{
}

// Resource created in load thread (CPU data)
struct TileLoadResource
{
    std::vector<engine::Point> points;
    glm::dmat4 transform{ 1.0 };
};

// Resource created in main thread (entity for cleanup)
struct TileMainResource
{
    ecs::Entity entity;
};

glm::dmat4 nodeLocalTransform(const CesiumGltf::Node& node)
{
    if (node.matrix.size() == 16)
    {
        const std::vector<double>& matrix = node.matrix;

        return glm::dmat4(
            matrix[0], matrix[1], matrix[2], matrix[3],
            matrix[4], matrix[5], matrix[6], matrix[7],
            matrix[8], matrix[9], matrix[10], matrix[11],
            matrix[12], matrix[13], matrix[14], matrix[15]
        );
    }

    // TRS fallback
    glm::dvec3 translation{ 0 };
    glm::dquat rotation{ 1, 0, 0, 0 };
    glm::dvec3 scale{ 1 };

    if (node.translation.size() == 3)
    {
        translation = { node.translation[0], node.translation[1],
            node.translation[2] };
    }
    if (node.scale.size() == 3)
    {
        scale = { node.scale[0], node.scale[1], node.scale[2] };
    }
    if (node.rotation.size() == 4)
    {
        rotation = { node.rotation[3], node.rotation[0],
            node.rotation[1], node.rotation[2] };
    }

    return glm::translate(glm::dmat4{ 1 }, translation)
        * glm::mat4_cast(rotation)
        * glm::scale(glm::dmat4{ 1 }, scale);
}

void computeWorldTransformForAllNodesRecursively(const CesiumGltf::Model& model, int32_t nodeIndex,
    const glm::dmat4& parent, std::vector<glm::dmat4>& out)
{
    assert(nodeIndex >= 0 && nodeIndex < (int32_t)model.nodes.size());

    const CesiumGltf::Node& node = model.nodes[nodeIndex];

    out[nodeIndex] = parent * nodeLocalTransform(node);

    for (int32_t childIndex : node.children)
    {
        computeWorldTransformForAllNodesRecursively(model, childIndex, out[nodeIndex], out);
    }
}

TileLoadResource loadPointsFromGltf(CesiumGltf::Model* model,
    glm::dmat4 transform)
{
    TileLoadResource out;

    // Check for node transform (cesium-native adds Z_UP_TO_Y_UP matrix for .pnts content)
    //std::vector<glm::dmat4> nodeTransforms = computeWorldTransformForAllNodesRecursively(model, 0, glm::dmat4{ 1 }, nodeTransforms);
    glm::dmat4 nodeTransform(1.0);
    if (!model->nodes.empty() && model->nodes[0].matrix.size() == 16)
    {
        const auto& m = model->nodes[0].matrix;
        nodeTransform = glm::dmat4(
            m[0], m[1], m[2], m[3],
            m[4], m[5], m[6], m[7],
            m[8], m[9], m[10], m[11],
            m[12], m[13], m[14], m[15]
        );
    }

    for (const auto& mesh : model->meshes)
    {
        for (const auto& primitive : mesh.primitives)
        {
            if (primitive.mode != CesiumGltf::MeshPrimitive::Mode::POINTS)
                continue;

            // Get POSITION attribute (required)
            auto itPosition = primitive.attributes.find("POSITION");
            if (itPosition == primitive.attributes.end())
            {
                continue;
            }

            const int32_t positionAccessorIndex = itPosition->second;
            if (positionAccessorIndex < 0 ||
                positionAccessorIndex >= static_cast<int32_t>(model->accessors.size()))
            {
                continue;
            }

            const CesiumGltf::Accessor& positionAccessor =
                model->accessors[positionAccessorIndex];

            if (positionAccessor.componentType != CesiumGltf::Accessor::ComponentType::FLOAT ||
                positionAccessor.type != CesiumGltf::Accessor::Type::VEC3)
            {
                continue;
            }

            if (positionAccessor.bufferView < 0 ||
                positionAccessor.bufferView >= static_cast<int32_t>(model->bufferViews.size()))
            {
                continue;
            }

            const CesiumGltf::BufferView& posBufferView =
                model->bufferViews[positionAccessor.bufferView];

            if (posBufferView.buffer < 0 ||
                posBufferView.buffer >= static_cast<int32_t>(model->buffers.size()))
            {
                continue;
            }

            const CesiumGltf::Buffer& posBuffer = model->buffers[posBufferView.buffer];

            const std::byte* posBase = posBuffer.cesium.data.data();
            const size_t posOffset = static_cast<size_t>(posBufferView.byteOffset) +
                static_cast<size_t>(positionAccessor.byteOffset);
            const size_t posStride = posBufferView.byteStride.has_value()
                ? static_cast<size_t>(*posBufferView.byteStride)
                : sizeof(float) * 3;
            const size_t count = static_cast<size_t>(positionAccessor.count);

            const std::byte* posPtr = posBase + posOffset;

            // Get COLOR_0 attribute (optional)
            const std::byte* colorPtr = nullptr;
            size_t colorStride = 0;
            bool hasColor = false;
            bool colorIsFloat = false;
            bool colorHasAlpha = false;

            auto itColor = primitive.attributes.find("COLOR_0");
            if (itColor != primitive.attributes.end())
            {
                const int32_t colorAccessorIndex = itColor->second;
                if (colorAccessorIndex >= 0 &&
                    colorAccessorIndex < static_cast<int32_t>(model->accessors.size()))
                {
                    const CesiumGltf::Accessor& colorAccessor =
                        model->accessors[colorAccessorIndex];

                    colorHasAlpha = (colorAccessor.type == CesiumGltf::Accessor::Type::VEC4);
                    bool validType = (colorAccessor.type == CesiumGltf::Accessor::Type::VEC3 ||
                        colorAccessor.type == CesiumGltf::Accessor::Type::VEC4);
                    colorIsFloat = (colorAccessor.componentType == CesiumGltf::Accessor::ComponentType::FLOAT);
                    bool validComponent = (colorAccessor.componentType == CesiumGltf::Accessor::ComponentType::UNSIGNED_BYTE ||
                        colorIsFloat);

                    if (validType && validComponent &&
                        colorAccessor.bufferView >= 0 &&
                        colorAccessor.bufferView < static_cast<int32_t>(model->bufferViews.size()))
                    {
                        const CesiumGltf::BufferView& colorBufferView =
                            model->bufferViews[colorAccessor.bufferView];

                        if (colorBufferView.buffer >= 0 &&
                            colorBufferView.buffer < static_cast<int32_t>(model->buffers.size()))
                        {
                            const CesiumGltf::Buffer& colorBuffer =
                                model->buffers[colorBufferView.buffer];

                            colorPtr = colorBuffer.cesium.data.data() +
                                static_cast<size_t>(colorBufferView.byteOffset) +
                                static_cast<size_t>(colorAccessor.byteOffset);

                            size_t componentSize = colorIsFloat ? sizeof(float) : sizeof(uint8_t);
                            size_t numComponents = colorHasAlpha ? 4 : 3;
                            colorStride = colorBufferView.byteStride.has_value()
                                ? static_cast<size_t>(*colorBufferView.byteStride)
                                : componentSize * numComponents;

                            hasColor = true;
                        }
                    }
                }
            }

            out.points.reserve(out.points.size() + count);
            for (size_t i = 0; i < count; i++)
            {
                const float* p = reinterpret_cast<const float*>(posPtr + i * posStride);

                // Apply node transform (handles Z_UP_TO_Y_UP for .pnts content)
                glm::dvec4 pos(p[0], p[1], p[2], 1.0);
                glm::dvec4 transformed = pos;

                engine::Point pt;
                pt.position = glm::vec3(transformed);

                // Read color (RGBA8 packed as 0xAABBGGRR)
                if (hasColor)
                {
                    const std::byte* c = colorPtr + i * colorStride;
                    uint8_t r, g, b, a;

                    if (colorIsFloat)
                    {
                        const float* cf = reinterpret_cast<const float*>(c);
                        r = static_cast<uint8_t>(std::clamp(cf[0], 0.0f, 1.0f) * 255.0f);
                        g = static_cast<uint8_t>(std::clamp(cf[1], 0.0f, 1.0f) * 255.0f);
                        b = static_cast<uint8_t>(std::clamp(cf[2], 0.0f, 1.0f) * 255.0f);
                        a = colorHasAlpha
                            ? static_cast<uint8_t>(std::clamp(cf[3], 0.0f, 1.0f) * 255.0f)
                            : 255;
                    }
                    else
                    {
                        const uint8_t* cu = reinterpret_cast<const uint8_t*>(c);
                        r = cu[0];
                        g = cu[1];
                        b = cu[2];
                        a = colorHasAlpha ? cu[3] : 255;
                    }

                    pt.rgba8 = (a << 24) | (b << 16) | (g << 8) | r;
                }
                else
                {
                    pt.rgba8 = 0xFFFFFFFF; // white fallback
                }

                out.points.push_back(pt);
            }
        }
    }

    // Store full transform: tileTransform * nodeTransform
    out.transform = /*transform */ nodeTransform;

    return out;
}

// transform: tile's accumulated transform from the 3D tiles
// tileset hierarchy (metadata).
CesiumAsync::Future<Cesium3DTilesSelection::TileLoadResultAndRenderResources>
PrepareResources::prepareInLoadThread(
    const CesiumAsync::AsyncSystem& asyncSystem,
    Cesium3DTilesSelection::TileLoadResult&& tileLoadResult,
    const glm::dmat4& transform,
    const std::any& /*rendererOptions*/)
{
    Cesium3DTilesSelection::TileLoadResultAndRenderResources out;
    out.result = std::move(tileLoadResult);

    CesiumGltf::Model* model = std::get_if<CesiumGltf::Model>(&out.result.contentKind);
    if (!model)
    {
        out.pRenderResources = nullptr;
        return asyncSystem.createResolvedFuture(std::move(out));
    }

    auto resource = std::make_unique<TileLoadResource>(
        loadPointsFromGltf(model, transform));

    out.pRenderResources = resource.release();

    return asyncSystem.createResolvedFuture(std::move(out));
}

void* PrepareResources::prepareInMainThread(Cesium3DTilesSelection::Tile& /*tile*/,
    void* pLoadThreadResult)
{
    auto* load = static_cast<TileLoadResource*>(pLoadThreadResult);
    if (!load || load->points.empty())
    {
        delete load;
        return nullptr;
    }

    // Create entity with point cloud, starting hidden for visibility sync
    auto entity = engine::createPointCloud(
        *device_,
        *world_,
        load->points,
        load->transform,
        ecs::NullEntity,
        true // hidden - visibility controlled by Tileset::update()
    );

    delete load;

    auto main = std::make_unique<TileMainResource>();
    main->entity = entity;
    return main.release();
}

void PrepareResources::free(
    Cesium3DTilesSelection::Tile& /*tile*/,
    void* pLoadThreadResult,
    void* pMainThreadResult) noexcept
{
    delete static_cast<TileLoadResource*>(pLoadThreadResult);

    auto* main = static_cast<TileMainResource*>(pMainThreadResult);
    if (main)
    {
        world_->destroy(main->entity);
        delete main;
    }
}

void PrepareResources::attachRasterInMainThread(
    const Cesium3DTilesSelection::Tile& /*tile*/,
    int32_t /*overlayTextureCoordinateID*/,
    const CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
    void* /*pMainThreadRendererResources*/,
    const glm::dvec2& /*translation*/,
    const glm::dvec2& /*scale*/)
{
}

void PrepareResources::detachRasterInMainThread(
    const Cesium3DTilesSelection::Tile& /*tile*/,
    int32_t /*overlayTextureCoordinateID*/,
    const CesiumRasterOverlays::RasterOverlayTile& /*rasterTile*/,
    void* /*pMainThreadRendererResources*/) noexcept
{
}

} // namespace tiles3d
