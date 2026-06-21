#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI

#include "tiles3d/detail/ResourcePreparer.hpp"
#include "tiles3d/detail/Content.hpp"

#include <CesiumAsync/AsyncSystem.h>
#include <CesiumGltf/Model.h>
#include <Cesium3DTilesSelection/Tile.h>

#include "graphics/Device.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "core/Log.hpp"

namespace tiles3d
{

namespace
{

// Data passed from load thread to main thread
using LoadThreadResult = std::vector<Primitive>;

} // anonymous namespace

ResourcePreparer::ResourcePreparer(graphics::Device& device)
	: device_(&device)
{
}

CesiumAsync::Future<Cesium3DTilesSelection::TileLoadResultAndRenderResources>
ResourcePreparer::prepareInLoadThread(const CesiumAsync::AsyncSystem& asyncSystem,
	Cesium3DTilesSelection::TileLoadResult&& tileLoadResult,
	const glm::dmat4& tileTransform, const std::any& /*rendererOptions*/)
{
	Cesium3DTilesSelection::TileLoadResultAndRenderResources out;
	out.result = std::move(tileLoadResult);

	CesiumGltf::Model* model = std::get_if<CesiumGltf::Model>(&out.result.contentKind);
	if (!model)
	{
		out.pRenderResources = nullptr;
		return asyncSystem.createResolvedFuture(std::move(out));
	}

	auto data = std::make_unique<LoadThreadResult>(content::load(*model, tileTransform));

	OP_LOG_DEBUG("tiles3d: prepareInLoadThread — {} primitives", data->size());

	out.pRenderResources = data.release();
	return asyncSystem.createResolvedFuture(std::move(out));
}

void* ResourcePreparer::prepareInMainThread(Cesium3DTilesSelection::Tile& tile,
	void* pLoadThreadResult)
{
	OP_LOG_TRACE("tiles3d: prepareInMainThread called, pLoadThreadResult={}",
		pLoadThreadResult);

	auto* primitives = static_cast<LoadThreadResult*>(pLoadThreadResult);
	if (!primitives || primitives->empty())
	{
		delete primitives;
		return nullptr;
	}

	// Use tile's geometric error as point spacing for CLOD.
	// For point clouds, geometric error approximates the average spacing between points.
	float pointSpacingMeters = static_cast<float>(tile.getGeometricError());
	if (pointSpacingMeters <= 0.0f)
	{
		pointSpacingMeters = 1.0f;  // Fallback
	}

	auto resource = std::make_unique<TileResource>();

	for (auto& primitive : *primitives)
	{
		std::visit([&](auto& data)
		{
			using T = std::decay_t<decltype(data)>;

			if constexpr (std::is_same_v<T, std::vector<engine::Point>>)
			{
				if (!data.empty())
				{
					// Create GPU buffer for points.
					graphics::Buffer vertexBuffer = device_->createBuffer(
						graphics::BufferDesc{
							.size = data.size() * sizeof(engine::Point),
							.usage = wgpu::BufferUsage::Vertex | wgpu::BufferUsage::CopyDst,
							.label = "tile_point_cloud"
						});

					device_->writeBuffer(vertexBuffer, 0,
						std::as_bytes(std::span{ data }));

					// primitive.worldMatrix is already Y-up (converted in Content.cpp).
					OP_LOG_INFO("tiles3d: prepared {} points, spacing={:.2f}",
						data.size(), pointSpacingMeters);

					resource->primitives.push_back(TilePrimitive{
						.vertexBuffer = std::move(vertexBuffer),
						.count = static_cast<uint32_t>(data.size()),
						.pointSpacingMeters = pointSpacingMeters,
						.localTransform = primitive.localToTilesetMatrix
					});
				}
			}
		}, primitive.content);
	}

	delete primitives;

	if (resource->primitives.empty())
	{
		return nullptr;
	}

	return resource.release();
}

void ResourcePreparer::free(Cesium3DTilesSelection::Tile& /*tile*/,
	void* pLoadThreadResult, void* pMainThreadResult) noexcept
{
	delete static_cast<LoadThreadResult*>(pLoadThreadResult);
	delete static_cast<TileResource*>(pMainThreadResult);
}

} // namespace tiles3d
