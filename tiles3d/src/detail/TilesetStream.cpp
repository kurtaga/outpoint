#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI

#include "tiles3d/detail/TilesetStream.hpp"

#include <mutex>
#include <unordered_map>

#include <glm/glm.hpp>

#include <CesiumAsync/AsyncSystem.h>
#include <CesiumCurl/CurlAssetAccessor.h>
#include <Cesium3DTilesContent/registerAllTileContentTypes.h>
#include <Cesium3DTilesSelection/Tileset.h>
#include <Cesium3DTilesSelection/TilesetViewGroup.h>
#include <Cesium3DTilesSelection/Tile.h>
#include <Cesium3DTilesSelection/BoundingVolume.h>
#include <CesiumGeometry/OrientedBoundingBox.h>

#include <spdlog/spdlog.h>

#include "core/Log.hpp"
#undef near
#undef far

#include "core/Assert.hpp"
#include "core/ThreadPool.hpp"
#include "tiles3d/Tileset.hpp"
#include "tiles3d/detail/Coords.hpp"
#include "tiles3d/detail/TaskProcessor.hpp"
#include "tiles3d/detail/ResourcePreparer.hpp"

namespace tiles3d::detail
{

namespace
{

Cesium3DTilesSelection::ViewState to_view_state(const TilesetViewState& view)
{
	using namespace coords;

	// Transform Y-up camera state to Z-up for cesium.
	glm::dvec3 positionZUp = glm::dvec3(Y_UP_TO_Z_UP *
		glm::dvec4(view.position, 1.0));
	glm::dvec3 directionZUp = glm::dvec3(Y_UP_TO_Z_UP *
		glm::dvec4(view.direction, 0.0));
	glm::dvec3 upZUp = glm::dvec3(Y_UP_TO_Z_UP *
		glm::dvec4(view.up, 0.0));

	return Cesium3DTilesSelection::ViewState(
		positionZUp, directionZUp, upZUp,
		view.viewportSize, view.horizontalFov, view.verticalFov);
}

} // anonymous namespace

struct TilesetStream::Impl
{
	// Owned cesium infrastructure (was a separate TilesetContext).
	std::shared_ptr<CesiumCurl::CurlAssetAccessor> assetAccessor;
	CesiumAsync::AsyncSystem asyncSystem;
	std::shared_ptr<spdlog::logger> logger;
	std::shared_ptr<ResourcePreparer> preparer;

	std::unique_ptr<Cesium3DTilesSelection::Tileset> cesium;

	// Root center in Y-up ECEF + bounding radius (cached when the root loads).
	glm::dvec3 rootCenterYUp{ 0.0 };
	double rootRadiusMeters = 0.0;
	bool rootLoaded = false;

	// Per-group persistent view groups for smooth LOD transitions.
	// Heap-allocated for stable addresses — a TilesetViewGroup registers itself
	// with the cesium Tileset and must not move after registration.
	std::unordered_map<entt::id_type,
		std::unique_ptr<Cesium3DTilesSelection::TilesetViewGroup>> groups;

	explicit Impl(core::ThreadPool& threadPool)
		: assetAccessor(std::make_shared<CesiumCurl::CurlAssetAccessor>())
		, asyncSystem(std::make_shared<TaskProcessor>(threadPool))
		, logger(spdlog::default_logger())
		, preparer(std::make_shared<ResourcePreparer>())
	{
	}
};

TilesetStream::TilesetStream(core::ThreadPool& threadPool,
	const TilesetSource& source)
	: impl_(std::make_unique<Impl>(threadPool))
{
	// Global, registered once regardless of how many tilesets exist.
	static std::once_flag contentTypesFlag;
	std::call_once(contentTypesFlag, []
	{
		Cesium3DTilesContent::registerAllTileContentTypes();
	});

	Cesium3DTilesSelection::TilesetExternals externals{
		.pAssetAccessor = impl_->assetAccessor,
		.pPrepareRendererResources = impl_->preparer,
		.asyncSystem = impl_->asyncSystem,
		.pLogger = impl_->logger
	};

	Cesium3DTilesSelection::TilesetOptions options;
	options.enableFogCulling = false;
	options.enableFrustumCulling = true;
	options.enableOcclusionCulling = false;
	options.maximumScreenSpaceError = source.maxScreenSpaceError;
	options.preloadAncestors = true;
	options.preloadSiblings = true;
	options.maximumSimultaneousTileLoads = source.maxSimultaneousLoads;
	options.mainThreadLoadingTimeLimit = 0.2;
	options.maximumCachedBytes = 512LL * 1024 * 1024;

	if (!source.uri.empty())
	{
		impl_->cesium = std::make_unique<Cesium3DTilesSelection::Tileset>(
			externals, source.uri, options);
	}
	else if (source.ion && source.ion->assetId != 0)
	{
		impl_->cesium = std::make_unique<Cesium3DTilesSelection::Tileset>(
			externals, source.ion->assetId, source.ion->accessToken,
			options, source.ion->apiUrl);
	}
	else
	{
		OP_CHECK(false && "TilesetSource must have either uri or ion set");
	}
}

TilesetStream::~TilesetStream() = default;
TilesetStream::TilesetStream(TilesetStream&&) noexcept = default;
TilesetStream& TilesetStream::operator=(TilesetStream&&) noexcept = default;

void TilesetStream::dispatchMainThreadTasks()
{
	impl_->asyncSystem.dispatchMainThreadTasks();
}

bool TilesetStream::tick()
{
	bool rootJustLoaded = false;
	if (!impl_->rootLoaded)
	{
		if (auto* root = impl_->cesium->getRootTile())
		{
			const auto& boundingVolume = root->getBoundingVolume();

			glm::dvec3 centerZUp =
				Cesium3DTilesSelection::getBoundingVolumeCenter(boundingVolume);
			impl_->rootCenterYUp = glm::dvec3(coords::Z_UP_TO_Y_UP *
				glm::dvec4(centerZUp, 1.0));

			// Bounding radius = half the box's space diagonal. Rotation-invariant,
			// so it's the same in Z-up and Y-up.
			const auto obb = Cesium3DTilesSelection::
				getOrientedBoundingBoxFromBoundingVolume(boundingVolume);
			impl_->rootRadiusMeters = 0.5 * glm::length(obb.getLengths());

			impl_->rootLoaded = true;
			rootJustLoaded = true;

			OP_LOG_INFO("tiles3d: root loaded, center Y-up = ({}, {}, {}), "
				"radius = {}",
				impl_->rootCenterYUp.x, impl_->rootCenterYUp.y,
				impl_->rootCenterYUp.z, impl_->rootRadiusMeters);
		}
	}

	// Process HTTP responses. Must happen before update() so newly loaded
	// tiles are available for selection.
	impl_->cesium->getExternals().pAssetAccessor->tick();

	return rootJustLoaded;
}

void TilesetStream::update(entt::entity group,
	std::span<const TilesetViewState> views)
{
	if (views.empty()) return;

	std::vector<Cesium3DTilesSelection::ViewState> viewStates;
	viewStates.reserve(views.size());
	for (const auto& view : views)
	{
		viewStates.push_back(to_view_state(view));
	}

	const auto key = entt::to_integral(group);
	auto it = impl_->groups.find(key);
	if (it == impl_->groups.end())
	{
		it = impl_->groups.emplace(key,
			std::make_unique<Cesium3DTilesSelection::TilesetViewGroup>()).first;
		impl_->cesium->registerLoadRequester(*it->second);
	}

	impl_->cesium->updateViewGroup(*it->second, viewStates);
}

void TilesetStream::loadTiles()
{
	impl_->cesium->loadTiles();
}

std::vector<TileLoaded> TilesetStream::drainLoaded()
{
	return impl_->preparer->drainLoaded();
}

std::vector<TileUnloaded> TilesetStream::drainUnloaded()
{
	return impl_->preparer->drainUnloaded();
}

std::vector<TileId> TilesetStream::selected(entt::entity group) const
{
	std::vector<TileId> result;

	const auto key = entt::to_integral(group);
	auto it = impl_->groups.find(key);
	if (it == impl_->groups.end()) return result;

	const auto& updateResult = it->second->getViewUpdateResult();

	// Only tiles fully loaded (Done state) have a TileResource; others point
	// at load-thread data.
	for (const auto& tile : updateResult.tilesToRenderThisFrame)
	{
		if (tile->getState() != Cesium3DTilesSelection::TileLoadState::Done)
		{
			continue;
		}

		auto* content = tile->getContent().getRenderContent();
		if (!content) continue;

		auto* resource = static_cast<TileResource*>(content->getRenderResources());
		if (!resource) continue;

		result.push_back(resource->id);
	}

	return result;
}

glm::dvec3 TilesetStream::rootCenter() const
{
	return impl_->rootCenterYUp;
}

double TilesetStream::rootRadius() const
{
	return impl_->rootRadiusMeters;
}

bool TilesetStream::isRootLoaded() const
{
	return impl_->rootLoaded;
}

} // namespace tiles3d::detail
