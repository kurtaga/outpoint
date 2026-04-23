#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI

#include "tiles3d/detail/Tileset.hpp"

#include <cmath>
#include <unordered_map>

#include <glm/glm.hpp>

#include <Cesium3DTilesSelection/Tileset.h>
#include <Cesium3DTilesSelection/TilesetViewGroup.h>
#include <Cesium3DTilesSelection/Tile.h>
#include <Cesium3DTilesSelection/BoundingVolume.h>
#include <Cesium3DTilesContent/registerAllTileContentTypes.h>
#include <CesiumCurl/CurlAssetAccessor.h>

#include <spdlog/spdlog.h>

#include "core/Log.hpp"
#undef near
#undef far

#include "core/Assert.hpp"
#include "core/ThreadPool.hpp"
#include "renderer/Device.hpp"
#include "tiles3d/detail/Coords.hpp"
#include "tiles3d/detail/TaskProcessor.hpp"
#include "tiles3d/detail/ResourcePreparer.hpp"
#include "engine/PointCloudPlugin.hpp"

namespace tiles3d
{

// --- TilesetContext ---

struct TilesetContext::Impl
{
	std::shared_ptr<CesiumCurl::CurlAssetAccessor> assetAccessor;
	CesiumAsync::AsyncSystem asyncSystem;
	std::shared_ptr<ResourcePreparer> resourcePreparer;
	std::shared_ptr<spdlog::logger> logger;

	Impl(renderer::Device& device, core::ThreadPool& threadPool)
		: assetAccessor(std::make_shared<CesiumCurl::CurlAssetAccessor>())
		, asyncSystem(std::make_shared<TaskProcessor>(threadPool))
		, resourcePreparer(std::make_shared<ResourcePreparer>(device))
		, logger(spdlog::default_logger())
	{
		Cesium3DTilesContent::registerAllTileContentTypes();
	}
};

TilesetContext::TilesetContext(renderer::Device& device,
	core::ThreadPool& threadPool)
	: impl_(std::make_unique<Impl>(device, threadPool))
{
}

TilesetContext::~TilesetContext() = default;
TilesetContext::TilesetContext(TilesetContext&&) noexcept = default;
TilesetContext& TilesetContext::operator=(TilesetContext&&) noexcept = default;

// --- Tileset ---

namespace
{

Cesium3DTilesSelection::ViewState to_view_state(const TilesetViewState& view)
{
	using namespace coords;

	// Transform Y-up camera state to Z-up for Cesium.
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

struct Tileset::Impl
{
	std::unique_ptr<Cesium3DTilesSelection::Tileset> cesium;

	// Root center in Y-up ECEF (cached when root loads).
	glm::dvec3 rootCenterYUp{ 0.0 };
	bool rootLoaded = false;

	// Per-group persistent view groups for smooth LOD transitions.
	// Heap-allocated via unique_ptr for stable addresses —
	// TilesetViewGroup registers itself with the cesium Tileset
	// and must not be moved/copied after registration.
	std::unordered_map<entt::id_type,
		std::unique_ptr<Cesium3DTilesSelection::TilesetViewGroup>> groups;
};

Tileset::Tileset(TilesetContext& context, const TilesetDesc& desc)
	: impl_(std::make_unique<Impl>())
{
	auto& ctx = *context.impl_;

	Cesium3DTilesSelection::TilesetExternals externals{
		.pAssetAccessor = ctx.assetAccessor,
		.pPrepareRendererResources = ctx.resourcePreparer,
		.asyncSystem = ctx.asyncSystem,
		.pLogger = ctx.logger
	};

	Cesium3DTilesSelection::TilesetOptions options;
	options.enableFogCulling = false;
	options.enableFrustumCulling = true;
	options.enableOcclusionCulling = false;
	options.maximumScreenSpaceError = desc.maxScreenSpaceError;
	options.preloadAncestors = true;
	options.preloadSiblings = true;
	options.maximumSimultaneousTileLoads = desc.maxSimultaneousLoads;
	options.mainThreadLoadingTimeLimit = 0.2;
	options.maximumCachedBytes = 512LL * 1024 * 1024;

	// Create tileset from URI or Cesium ion
	if (!desc.uri.empty())
	{
		impl_->cesium = std::make_unique<Cesium3DTilesSelection::Tileset>(
			externals, desc.uri, options);
	}
	else if (desc.ion && desc.ion->assetId != 0)
	{
		impl_->cesium = std::make_unique<Cesium3DTilesSelection::Tileset>(
			externals, desc.ion->assetId, desc.ion->accessToken,
			options, desc.ion->apiUrl);
	}
	else
	{
		OP_CHECK(false && "TilesetDesc must have either uri or ion set");
	}
}

Tileset::~Tileset() = default;
Tileset::Tileset(Tileset&&) noexcept = default;
Tileset& Tileset::operator=(Tileset&&) noexcept = default;

bool Tileset::tick()
{
	auto& externals = impl_->cesium->getExternals();

	// Pump cesium's main-thread task queue first so that continuations
	// scheduled by worker-thread fetches (e.g. parsing tileset.json)
	// actually execute, which is what eventually populates getRootTile().
	externals.asyncSystem.dispatchMainThreadTasks();

	// Process HTTP responses + completed tile loads.
	// Must happen BEFORE updateGroup so newly loaded tiles
	// are available for selection.
	externals.pAssetAccessor->tick();

	// Check if root just loaded this frame.
	bool rootJustLoaded = false;
	if (!impl_->rootLoaded)
	{
		if (auto* root = impl_->cesium->getRootTile())
		{
			glm::dvec3 centerZUp = Cesium3DTilesSelection::
				getBoundingVolumeCenter(root->getBoundingVolume());
			impl_->rootCenterYUp = glm::dvec3(coords::Z_UP_TO_Y_UP *
				glm::dvec4(centerZUp, 1.0));

			impl_->rootLoaded = true;
			rootJustLoaded = true;

			OP_LOG_INFO("tiles3d: root loaded, center Y-up = ({}, {}, {})",
				impl_->rootCenterYUp.x, impl_->rootCenterYUp.y,
				impl_->rootCenterYUp.z);
		}
	}

	return rootJustLoaded;
}

void Tileset::loadTiles()
{
	impl_->cesium->loadTiles();
}

void Tileset::updateGroup(entt::entity group,
	std::span<const TilesetViewState> views)
{
	if (views.empty()) return;

	std::vector<Cesium3DTilesSelection::ViewState> viewStates;
	viewStates.reserve(views.size());
	for (const auto& view : views)
	{
		viewStates.push_back(to_view_state(view));
	}

	auto key = entt::to_integral(group);
	auto it = impl_->groups.find(key);
	if (it == impl_->groups.end())
	{
		it = impl_->groups.emplace(key,
			std::make_unique<Cesium3DTilesSelection::TilesetViewGroup>()).first;
		impl_->cesium->registerLoadRequester(*it->second);
	}

	impl_->cesium->updateViewGroup(*it->second, viewStates);
}

std::vector<VisibleTile> Tileset::collectVisibleTiles(
	entt::entity group) const
{
	std::vector<VisibleTile> result;

	auto key = entt::to_integral(group);
	auto it = impl_->groups.find(key);
	if (it == impl_->groups.end()) return result;

	{
		auto& viewGroup = *it->second;
		const auto& updateResult = viewGroup.getViewUpdateResult();

		// Only collect tiles that are fully loaded (Done state).
		// Tiles in ContentLoading may have getRenderResources()
		// pointing to load-thread data, not a TileResource*.
		for (const auto& tile : updateResult.tilesToRenderThisFrame)
		{
			if (tile->getState() !=
				Cesium3DTilesSelection::TileLoadState::Done)
			{
				continue;
			}

			auto* content = tile->getContent().getRenderContent();
			if (!content) continue;

			auto* res = static_cast<TileResource*>(
				content->getRenderResources());
			if (!res) continue;

			for (auto& primitive : res->primitives)
			{
				result.push_back(VisibleTile{
					.points = renderer::BufferSpan{
						.buffer = &primitive.vertexBuffer,
						.offsetBytes = 0,
						.sizeBytes = static_cast<uint64_t>(
							primitive.count *
							sizeof(engine::Point))
					},
					.count = primitive.count,
					.pointSpacingMeters = primitive.pointSpacingMeters,
					.localTransform = primitive.localTransform
				});
			}
		}
	}

	return result;
}

glm::dvec3 Tileset::rootCenter() const
{
	return impl_->rootCenterYUp;
}

bool Tileset::isRootLoaded() const
{
	return impl_->rootLoaded;
}

} // namespace tiles3d
