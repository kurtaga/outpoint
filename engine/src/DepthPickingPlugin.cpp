#include "engine/DepthPickingPlugin.hpp"

#include <algorithm>
#include <cstring>
#include <limits>

#include "engine/CameraPlugin.hpp"
#include "engine/Engine.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/PickingPlugin.hpp"
#include "engine/ReadbackPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/ViewPlugin.hpp"

namespace engine
{

namespace // anonymous
{

struct ReadbackDepthData
{
	entt::entity viewEntity;
};

struct DepthImage
{
	std::vector<float> texels;

	std::uint32_t width = 0;
	std::uint32_t height = 0;
	// Readback rows are padded to 256 bytes,
	// so a row can hold more texels than the image is wide.
	std::uint32_t texelsPerRow = 0;

	[[nodiscard]] float operator[](std::uint32_t x, std::uint32_t y) const
	{
		OP_ASSERT(
			x < width && y < height && "Requested depth texel out of bounds");

		return texels[std::size_t{y} * texelsPerRow + x];
	}
};

// TODO: make the search radius customizable (e.g. a component on the camera).
void pick_depth(entt::registry& registry)
{
	for (auto&& [entity, pickPosition, pickRay, depthImage, camera, projection,
			 worldTransform] : registry
			 .view<PickPosition, PickRay, DepthImage, Camera,
				 PerspectiveProjection, WorldTransform>()
			 .each())
	{
		if (depthImage.width != camera.pixelViewport.width ||
			depthImage.height != camera.pixelViewport.height)
		{
			continue; // the image is from before a resize
		}

		// Signed, so the search window can be clamped at the image edges.
		const auto px = static_cast<std::int32_t>(pickPosition.x);
		const auto py = static_cast<std::int32_t>(pickPosition.y);
		const auto width = static_cast<std::int32_t>(depthImage.width);
		const auto height = static_cast<std::int32_t>(depthImage.height);

		if (px < 0 || py < 0 || px >= width || py >= height)
		{
			continue; // pick position is outside the depth image
		}

		constexpr std::int32_t radius = 32;

		std::int32_t hitX = px;
		std::int32_t hitY = py;
		float depth = depthImage[hitX, hitY];

		if (depth <= 0.0f)
		{
			// Nothing rasterized under the cursor.
			const std::int32_t x0 = std::max(px - radius, 0);
			const std::int32_t y0 = std::max(py - radius, 0);
			const std::int32_t x1 = std::min(px + radius, width - 1);
			const std::int32_t y1 = std::min(py + radius, height - 1);

			std::int32_t bestDistSq = std::numeric_limits<std::int32_t>::max();

			for (std::int32_t y = y0; y <= y1; ++y)
			{
				for (std::int32_t x = x0; x <= x1; ++x)
				{
					const float d = depthImage[x, y];
					const std::int32_t distSq =
						(x - px) * (x - px) + (y - py) * (y - py);

					if (d > 0.0f && distSq < bestDistSq)
					{
						bestDistSq = distSq;
						depth = d;
						hitX = x;
						hitY = y;
					}
				}
			}
		}

		if (depth <= 0.0f)
		{
			continue; // nothing rasterized in the region
		}

		const glm::dmat4 clipToView = glm::inverse(glm::dmat4{
			projection.toMatrix(*camera.pixelViewport.aspectRatio()),
		});

		const glm::dvec3 viewPosition = picking::ndc_to_view(
			glm::dvec3{
				picking::pixel_to_ndc(
					glm::uvec2{hitX, hitY}, camera.pixelViewport),
				depth,
			},
			clipToView);

		const glm::dvec3 point{
			worldTransform.localToWorld * glm::dvec4{viewPosition, 1.0},
		};

		registry.get_or_emplace<PickHits>(entity).hits.push_back(PickHit{
			.t = glm::length(point - pickRay.ray.origin),
			.position = point,
		});
	}
}

void readback_depth(entt::registry& renderRegistry)
{
	auto& readbacks = renderRegistry.ctx().get<Readbacks>();

	// FIXME: control when the readback happens (e.g. if mouse is not in the
	// viewport it makes no sense to readback. Careful, you also have to remove
	// stale DepthImage (nothing removes it).
	for (auto&& [entity, depthTarget] :
		renderRegistry.view<ViewDepthTarget>().each())
	{
		readbacks.request(depthTarget.cachedTexture.texture,
			ReadbackDepthData{
				.viewEntity = entity,
			});
	}
}

// Triggered in Extract stage.
void on_readback_depth_complete(
	entt::registry& renderRegistry, const ReadbackCompleteEvent& event)
{
	const auto* data = entt::any_cast<ReadbackDepthData>(&event.data);

	if (!data)
	{
		return;
	}

	if (!renderRegistry.valid(data->viewEntity))
	{
		return; // the view went away while the readback was in flight
	}

	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();
	entt::entity cameraEntity =
		renderRegistry.get<MainEntity>(data->viewEntity);

	if (!mainRegistry.valid(cameraEntity))
	{
		return;
	}

	// Reuse, as to not reallocate large vector every frame.
	auto& image = mainRegistry.get_or_emplace<DepthImage>(cameraEntity);

	image.width = event.width;
	image.height = event.height;
	image.texelsPerRow =
		event.bytesPerRow / static_cast<std::uint32_t>(sizeof(float));
	image.texels.resize(event.bytes.size() / sizeof(float));
	std::memcpy(image.texels.data(), event.bytes.data(),
		image.texels.size() * sizeof(float));
}

} // anonymous namespace

void DepthPickingPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(DepthPickingPlugin, PickingPlugin);
	OP_REQUIRE_PLUGIN(DepthPickingPlugin, ReadbackPlugin);
}

void DepthPickingPlugin::build(Engine& engine)
{
	auto& renderRegistry = engine.registry<Render>();

	OP_ADD_SYSTEM(Main, PreUpdate, pick_depth).in<PickingSet>();

	// Triggered in Extract stage.
	renderRegistry.ctx()
		.get<entt::dispatcher>()
		.sink<ReadbackCompleteEvent>()
		.connect<&on_readback_depth_complete>(renderRegistry);

	OP_ADD_SYSTEM(Render, Extract, readback_depth);
}

} // namespace engine
