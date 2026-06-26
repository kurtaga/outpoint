#pragma once

#include <vector>

#include <glm/glm.hpp>
#include <Cesium3DTilesSelection/IPrepareRendererResources.h>

#include "tiles3d/detail/TilesetStream.hpp"

namespace tiles3d::detail
{

// The cesium-held main-thread render resource. We don't store GPU data here
// anymore (the engine uploads); it just carries the tile's stable id so free()
// can emit the matching unload event.
struct TileResource
{
	TileId id = 0;
};

// Bridges cesium's IPrepareRendererResources to the engine: decodes glTF to CPU
// points on the load thread, then on the main thread emits TileLoaded/Unloaded
// events that the plugin drains. No GPU work, no engine registry coupling.
class ResourcePreparer final :
	public Cesium3DTilesSelection::IPrepareRendererResources
{
public:
	// Tile content lifecycle.
	CesiumAsync::Future<Cesium3DTilesSelection::TileLoadResultAndRenderResources>
		prepareInLoadThread(const CesiumAsync::AsyncSystem& asyncSystem,
			Cesium3DTilesSelection::TileLoadResult&& tileLoadResult,
			const glm::dmat4& transform,
			const std::any& rendererOptions) override;

	void* prepareInMainThread(Cesium3DTilesSelection::Tile& tile,
		void* pLoadThreadResult) override;

	void free(Cesium3DTilesSelection::Tile& tile,
		void* pLoadThreadResult, void* pMainThreadResult) noexcept override;

	// Moves out the events accumulated since the last drain (main thread only).
	[[nodiscard]] std::vector<TileLoaded> drainLoaded();
	[[nodiscard]] std::vector<TileUnloaded> drainUnloaded();

	// Raster overlays (not supported - inline stubs)
	void* prepareRasterInLoadThread(CesiumGltf::ImageAsset&,
		const std::any&) override { return nullptr; }

	void* prepareRasterInMainThread(CesiumRasterOverlays::RasterOverlayTile&,
		void*) override { return nullptr; }

	void freeRaster(const CesiumRasterOverlays::RasterOverlayTile&,
		void*, void*) noexcept override {}

	// Raster attachment (not supported - inline stubs)
	void attachRasterInMainThread(const Cesium3DTilesSelection::Tile&,
		int32_t, const CesiumRasterOverlays::RasterOverlayTile&,
		void*, const glm::dvec2&, const glm::dvec2&) override {}

	void detachRasterInMainThread(const Cesium3DTilesSelection::Tile&,
		int32_t, const CesiumRasterOverlays::RasterOverlayTile&,
		void*) noexcept override {}

private:
	// prepareInMainThread / free run on the main thread (same as the plugin's
	// drain), so plain vectors + counter need no synchronization.
	TileId nextId_ = 1;
	std::vector<TileLoaded> loaded_;
	std::vector<TileUnloaded> unloaded_;
};

} // namespace tiles3d::detail
