#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>

#include <glm/vec3.hpp>

#include "core/Matrix.hpp"

namespace renderer
{

class Device;
class Buffer;

} // namespace renderer

namespace core
{

class ThreadPool;

} // namespace core

namespace engine
{

struct ViewGroups;

} // namespace engine

namespace tiles3d
{

struct IonSource
{
    int64_t assetId = 0;
    std::string accessToken;
    std::string apiUrl = "https://api.cesium.com/";
};

struct TilesetDesc
{
    // Load by URI (direct tileset.json URL).
    std::string uri;
    // If uri not set, load from Cesium ion.
    std::optional<IonSource> ion;

    double maxScreenSpaceError = 16.0;
    uint32_t maxSimultaneousLoads = 8;
};

#define TILES3D_ENABLE_METRICS 1
#if TILES3D_ENABLE_METRICS

struct TilesetMetrics
{
    size_t tilesRendered = 0;
    size_t tilesLoading = 0;
    size_t tilesTotal = 0;
};

#endif

// Visible tile data returned by visibleTiles().
// Used by systems::extract() to create render entities.
struct VisibleTile
{
    const renderer::Buffer* vertexBuffer = nullptr;
    uint32_t count = 0;
    float pointSpacingMeters = 1.0f;
    core::Matrix4d localTransform;
    uint32_t viewGroupMask = 0;
};

// Internal class managing cesium-native tileset.
// Users interact via systems, not directly with this class.
class Tileset
{
public:
    Tileset(const TilesetDesc& desc, renderer::Device& device,
            core::ThreadPool& threadPool);

    // NOTE: Due to PIMPL, Impl is forward-declared, so it is an incomplete type
    // in any TU that includes this header. std::unique_ptr can hold an
    // incomplete type, but the destructor must see a complete type because it
    // does delete Impl inside the smart pointer deleter (via std::default_delete).
    // Therefore destructor (must not be in-line) is defined out-of-line in the
    // .cpp file, where Impl is fully defined.
    ~Tileset();

    Tileset(const Tileset&) = delete;
    Tileset& operator=(const Tileset&) = delete;
    Tileset(Tileset&&) noexcept = default;
    Tileset& operator=(Tileset&&) noexcept = default;

    // Called by systems with world transform from entity's Transform component.
    // Returns true if root tile just loaded this frame (for event firing).
    bool update(const core::Matrix4d& worldTransform,
                const engine::ViewGroups& viewGroups);

    // Returns visible tiles after update().
    // Each tile has buffer data and local transform to combine with entity transform.
    [[nodiscard]] std::span<const VisibleTile> visibleTiles() const;

    // Root center in ECEF Y-up (valid after root loads).
    [[nodiscard]] glm::dvec3 rootCenter() const;

#if TILES3D_ENABLE_METRICS
    [[nodiscard]] TilesetMetrics metrics() const;
#endif

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace tiles3d
