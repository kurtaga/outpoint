#pragma once

#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include <glm/glm.hpp>
#include <entt/entt.hpp>

#include "renderer/BufferSpan.hpp"

namespace renderer
{

class Device;

} // namespace renderer

namespace core
{

class ThreadPool;

} // namespace core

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

// Camera state for cesium-native visibility computation.
struct TilesetViewState
{
	glm::dvec3 position{ 0.0 };
	glm::dvec3 direction{ 0.0, 0.0, -1.0 };
	glm::dvec3 up{ 0.0, 1.0, 0.0 };
	glm::dvec2 viewportSize{ 1.0 };
	double horizontalFov = 1.0;
	double verticalFov = 1.0;
};

// Visible tile data returned by visibleTiles().
struct VisibleTile
{
	renderer::BufferSpan points;
	uint32_t count = 0;
	float pointSpacingMeters = 1.0f;
	glm::dmat4 localTransform{ 1.0 };
};

// Shared infrastructure for all tilesets.
// Owns the async system, asset accessor, resource preparer, and logger.
// Created once by TilesetPlugin, stored in ctx.
class TilesetContext
{
public:
	TilesetContext(renderer::Device& device, core::ThreadPool& threadPool);
	~TilesetContext();

	// Non-copyable.
	TilesetContext(const TilesetContext&) = delete;
	TilesetContext& operator=(const TilesetContext&) = delete;

	// Moveable.
	TilesetContext(TilesetContext&&) noexcept;
	TilesetContext& operator=(TilesetContext&&) noexcept;

private:
	friend class Tileset;
	struct Impl;
	std::unique_ptr<Impl> impl_;
};

// Manages a single cesium-native tileset.
// Created per tileset entity with direct ownership.
class Tileset
{
public:
	Tileset(TilesetContext& context, const TilesetDesc& desc);
	~Tileset();

	// Non-copyable.
	Tileset(const Tileset&) = delete;
	Tileset& operator=(const Tileset&) = delete;

	// Moveable.
	Tileset(Tileset&&) noexcept;
	Tileset& operator=(Tileset&&) noexcept;

	// Process async responses. Call once per frame before updateGroup.
	// Returns true if the root tile just loaded this frame.
	bool tick();

	// Per-group tile selection. Persistent TilesetViewGroup is
	// created on first call and reused for smooth LOD transitions.
	void updateGroup(entt::entity group,
		std::span<const TilesetViewState> views);

	// Kick off loading for tiles requested by updateGroup.
	// Call once per frame after all updateGroup calls.
	void loadTiles();

	// Collects visible tiles for a specific group from cesium's
	// persisted results. Safe to call between update/updateGroup
	// and the next frame's update — results are valid until then.
	[[nodiscard]] std::vector<VisibleTile> collectVisibleTiles(
		entt::entity group) const;

	// Root center in ECEF Y-up (valid after root loads).
	[[nodiscard]] glm::dvec3 rootCenter() const;

	// Whether the root tile has loaded.
	[[nodiscard]] bool isRootLoaded() const;

private:
	struct Impl;
	std::unique_ptr<Impl> impl_;
};

} // namespace tiles3d
