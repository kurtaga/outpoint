#pragma once

#include <memory>

#include <glm/vec3.hpp>

#include "ecs/Entity.hpp"

namespace tiles3d
{

class Tileset;

// Component that wraps the Tileset class.
// Tileset is a scene entity; individual tiles are managed internally.
struct TilesetComponent
{
    std::shared_ptr<Tileset> tileset;
};

// Event: fired once when tileset root tile loads.
// Subscribe to this to react to tileset becoming ready.
struct TilesetRootLoaded
{
    ecs::Entity entity;
    glm::dvec3 centerEcef;
};

} // namespace tiles3d
