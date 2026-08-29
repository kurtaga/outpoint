#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <variant>

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <Cesium3DTilesSelection/TilesetViewGroup.h>

#include "math/Obb.hpp"

// Forward declarations.
namespace engine
{

class Engine;

} // namespace engine

namespace Cesium3DTilesSelection
{

class Tile;

} // namespace Cesium3DTilesSelection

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
	std::variant<std::string, CesiumIon> source;

	double maximumScreenSpaceError = 16.0;
	std::int64_t maximumCachedBytes = 1512LL * 1024 * 1024;
	bool enableLodTransitionPeriod = false;
	float lodTransitionLength = 1.0f;

	static void on_construct(entt::registry& registry, entt::entity entity);
};

struct Tile
{
	double geometricError = 0.0;
	float opacity = 1.0f; // TODO: currently unused.

	// For internal use only.
	const Cesium3DTilesSelection::Tile* cesium = nullptr;
};

struct RootTileLoadedEvent
{
	entt::entity tileset = entt::null;

	math::Obb<double> obb;
};

struct TilesPlugin
{
	void require(engine::Engine& engine);

	void build(engine::Engine& engine);
};

} // namespace tiles3d