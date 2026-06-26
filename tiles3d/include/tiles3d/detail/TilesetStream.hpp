#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include <glm/glm.hpp>
#include <entt/entt.hpp>

#include "tiles3d/detail/Content.hpp"

namespace core
{

class ThreadPool;

} // namespace core

namespace tiles3d
{

struct TilesetSource;

} // namespace tiles3d

namespace tiles3d::detail
{

// Stable per-tile identity, assigned when a tile's content is prepared.
using TileId = uint64_t;

// Lifecycle deltas crossing the cesium → ECS seam. A tile's primitives carry
// CPU point data (the engine owns GPU upload).
struct TileLoaded
{
	TileId id = 0;
	std::vector<Primitive> primitives;
};

struct TileUnloaded
{
	TileId id = 0;
};

// Camera state for cesium visibility computation (engine Y-up convention).
struct TilesetViewState
{
	glm::dvec3 position{ 0.0 };
	glm::dvec3 direction{ 0.0, 0.0, -1.0 };
	glm::dvec3 up{ 0.0, 1.0, 0.0 };
	glm::dvec2 viewportSize{ 1.0 };
	double horizontalFov = 1.0;
	double verticalFov = 1.0;
};

// Self-contained cesium tileset wrapper: owns the async system, asset accessor,
// logger, ResourcePreparer, the cesium Tileset, and per-group view state. All
// cesium types live behind the pimpl, so this header stays cesium-free and the
// plugin drives a tileset through plain data (ids, points, view states).
class TilesetStream
{
public:
	TilesetStream(core::ThreadPool& threadPool, const TilesetSource& source);
	~TilesetStream();

	TilesetStream(const TilesetStream&) = delete;
	TilesetStream& operator=(const TilesetStream&) = delete;

	TilesetStream(TilesetStream&&) noexcept;
	TilesetStream& operator=(TilesetStream&&) noexcept;

	// Runs queued main-thread continuations. Cesium 0.59+ no longer does this
	// inside loadTiles/updateViewGroup, so we pump it once per frame or
	// downloaded tiles never finalize.
	void dispatchMainThreadTasks();

	// Processes async responses. Returns true the frame the root just loaded.
	bool tick();

	// Per-group tile selection. A persistent cesium view group is created on
	// first use of a group key and reused for smooth LOD transitions.
	void update(entt::entity group, std::span<const TilesetViewState> views);

	// Kicks off loading for tiles requested by update().
	void loadTiles();

	// Moves out the lifecycle deltas accumulated since the last drain.
	[[nodiscard]] std::vector<TileLoaded> drainLoaded();
	[[nodiscard]] std::vector<TileUnloaded> drainUnloaded();

	// Tiles cesium selected for this group's last update, as stable ids.
	[[nodiscard]] std::vector<TileId> selected(entt::entity group) const;

	[[nodiscard]] glm::dvec3 rootCenter() const;
	[[nodiscard]] double rootRadius() const;
	[[nodiscard]] bool isRootLoaded() const;

private:
	struct Impl;
	std::unique_ptr<Impl> impl_;
};

} // namespace tiles3d::detail
