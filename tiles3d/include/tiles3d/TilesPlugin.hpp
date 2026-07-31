#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

namespace engine
{
class Engine;
}

namespace tiles3d
{

struct CesiumIon
{
	static constexpr std::string_view API_URL = "https://api.cesium.com/";

	std::int64_t assetId = 0;
	std::string accessToken;
};

struct Tileset
{
	// TODO: support local sources.
	CesiumIon ion;

	double maximumScreenSpaceError = 16.0;
	std::int64_t maximumCachedBytes = 512LL * 1024 * 1024;
	bool enableLodTransitionPeriod = false;
	float lodTransitionLength = 1.0f;

	static void on_construct(entt::registry& registry,
		entt::entity entity);
};

// Root bounding sphere in the tileset's own space,
// attached once the root loads.
// In practice, should be combined with the entity's GlobalTransform.
struct TilesetBounds
{
	glm::dvec3 center{ 0.0 };
	double radius = 0.0;
};

// Fired once when a tileset's root has loaded
// and its TilesetBounds are also available.
struct TilesetLoadedEvent
{
	entt::entity entity = entt::null;
};

struct Tile
{
	double geometricError = 0.0;
};

struct TileOpacity
{
	float percentage = 1.0;
};


struct TilesPlugin
{
	void require(engine::Engine& engine);

	void build(engine::Engine& engine);
};

} // namespace tiles3d