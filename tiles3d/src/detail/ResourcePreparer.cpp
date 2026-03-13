#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI

#include "tiles3d/detail/ResourcePreparer.hpp"
#include "tiles3d/detail/Content.hpp"

#include <CesiumAsync/AsyncSystem.h>
#include <CesiumGltf/Model.h>
#include <Cesium3DTilesSelection/Tile.h>

#include "renderer/Device.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "core/Log.hpp"

namespace tiles3d
{

namespace
{

// Data passed from load thread to main thread
using LoadThreadResult = std::vector<Primitive>;

} // anonymous namespace

ResourcePreparer::ResourcePreparer(renderer::Device& device)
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

	out.pRenderResources = data.release();
	return asyncSystem.createResolvedFuture(std::move(out));
}

void* ResourcePreparer::prepareInMainThread(Cesium3DTilesSelection::Tile& tile,
	void* pLoadThreadResult)
{

	auto* primitives = static_cast<LoadThreadResult*>(pLoadThreadResult);
	if (!primitives || primitives->empty())
	{
		delete primitives;
		return nullptr;
	}

	float pointSpacingMeters = static_cast<float>(tile.getGeometricError());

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
					renderer::Buffer vertexBuffer = device_->createBuffer(
						renderer::BufferDesc{
							.size = data.size() * sizeof(engine::Point),
							.usage = renderer::BufferUsage::Vertex,
							.label = "tile_point_cloud"
						});

					device_->writeBuffer(vertexBuffer, 0,
						std::as_bytes(std::span{ data }));

					// primitive.worldMatrix is already Y-up (converted in Content.cpp).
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
