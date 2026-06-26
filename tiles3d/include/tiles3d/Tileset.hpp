#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include <glm/glm.hpp>
#include <entt/entt.hpp>

namespace tiles3d
{

// Cesium ion asset source.
struct IonSource
{
	int64_t assetId = 0;
	std::string accessToken;
	std::string apiUrl = "https://api.cesium.com/";
};

// Add this component to an entity to stream a 3D Tileset into the world.
// Give the entity a Transform to place the tileset; tiles inherit it.
struct TilesetSource
{
	// Load by URI (direct tileset.json URL).
	std::string uri;

	// If uri is empty, load from Cesium ion.
	std::optional<IonSource> ion;

	double maxScreenSpaceError = 16.0;
	uint32_t maxSimultaneousLoads = 8;
};

// Dispatched once, the frame a tileset's root tile loads. center is in the
// engine's Y-up world space — handy for framing the camera.
struct TilesetRootLoaded
{
	entt::entity entity = entt::null;
	glm::dvec3 center{ 0.0 };
	double radius = 0.0;
};

// Dispatched if a tileset fails to load.
struct TilesetLoadFailed
{
	entt::entity entity = entt::null;
	std::string error;
};

} // namespace tiles3d
