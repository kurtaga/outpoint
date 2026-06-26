#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI

#include "tiles3d/detail/ResourcePreparer.hpp"
#include "tiles3d/detail/Content.hpp"

#include <memory>
#include <utility>

#include <CesiumAsync/AsyncSystem.h>
#include <CesiumGltf/Model.h>
#include <Cesium3DTilesSelection/Tile.h>

#include "core/Log.hpp"

namespace tiles3d::detail
{

namespace
{

// Data handed from the load thread to the main thread.
using LoadThreadResult = std::vector<Primitive>;

} // anonymous namespace

CesiumAsync::Future<Cesium3DTilesSelection::TileLoadResultAndRenderResources>
ResourcePreparer::prepareInLoadThread(const CesiumAsync::AsyncSystem& asyncSystem,
	Cesium3DTilesSelection::TileLoadResult&& tileLoadResult,
	const glm::dmat4& transform, const std::any& /*rendererOptions*/)
{
	Cesium3DTilesSelection::TileLoadResultAndRenderResources out;
	out.result = std::move(tileLoadResult);

	CesiumGltf::Model* model =
		std::get_if<CesiumGltf::Model>(&out.result.contentKind);
	if (!model)
	{
		out.pRenderResources = nullptr;
		return asyncSystem.createResolvedFuture(std::move(out));
	}

	// Decode glTF to CPU primitives here (off the main thread). No GPU work.
	auto data = std::make_unique<LoadThreadResult>(content::load(*model, transform));

	OP_LOG_DEBUG("tiles3d: prepareInLoadThread — {} primitives", data->size());

	out.pRenderResources = data.release();
	return asyncSystem.createResolvedFuture(std::move(out));
}

void* ResourcePreparer::prepareInMainThread(Cesium3DTilesSelection::Tile& /*tile*/,
	void* pLoadThreadResult)
{
	// Once prepareInMainThread runs, cesium passes nullptr for the load-thread
	// result to free(), so we own (and delete) it here.
	std::unique_ptr<LoadThreadResult> primitives(
		static_cast<LoadThreadResult*>(pLoadThreadResult));
	if (!primitives || primitives->empty())
	{
		return nullptr;
	}

	const TileId id = nextId_++;

	// Move the CPU points into a load event; the engine uploads them.
	loaded_.push_back(TileLoaded{
		.id = id,
		.primitives = std::move(*primitives),
	});

	return new TileResource{ .id = id };
}

void ResourcePreparer::free(Cesium3DTilesSelection::Tile& /*tile*/,
	void* pLoadThreadResult, void* pMainThreadResult) noexcept
{
	if (auto* resource = static_cast<TileResource*>(pMainThreadResult))
	{
		unloaded_.push_back(TileUnloaded{ .id = resource->id });
		delete resource;
	}

	delete static_cast<LoadThreadResult*>(pLoadThreadResult);
}

std::vector<TileLoaded> ResourcePreparer::drainLoaded()
{
	return std::exchange(loaded_, {});
}

std::vector<TileUnloaded> ResourcePreparer::drainUnloaded()
{
	return std::exchange(unloaded_, {});
}

} // namespace tiles3d::detail
