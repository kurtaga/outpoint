#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>

#include <glm/vec3.hpp>

namespace renderer
{

class Device;

} // namespace renderer

namespace ecs
{

class World;

} // namespace ecs

namespace core
{

class ThreadPool;

} // namespace core

namespace engine
{

struct View;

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
    std::string url;                  // if non-empty: load from URL
    std::optional<IonSource> ion;     // if set: load from Cesium ion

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

class Tileset
{
public:
    Tileset(const TilesetDesc& desc, renderer::Device& device,
            ecs::World& world, core::ThreadPool& threadPool);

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

    void update(std::span<const engine::View> views);

#if TILES3D_ENABLE_METRICS
    [[nodiscard]] TilesetMetrics metrics() const;
#endif

    // Register a callback to be invoked once when the root tile loads.
    // Provides the tileset center in world coordinates (Y-up).
    void onRootLoaded(std::function<void(const glm::dvec3& center)> callback);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace tiles3d
