#pragma once

#include <memory>
#include <span>
#include <string>

// Forward declarations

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

} //namespace engine

namespace tiles3d
{

struct TilesetDesc
{
    std::string url;
};

struct TilesetUpdateResult
{
    size_t tilesRendered = 0;
};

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

    // Non-copyable.
    Tileset(const Tileset&) = delete;
    Tileset& operator=(const Tileset&) = delete;

    // Moveable.
    Tileset(Tileset&&) noexcept = default;
    Tileset& operator=(Tileset&&) noexcept = default;

    TilesetUpdateResult update(std::span<const engine::View> views);

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace tiles3d
