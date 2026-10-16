#include "engine/DepthPickingPlugin.hpp"

#include <cstring>

#include "engine/CameraPlugin.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/PickingPlugin.hpp"
#include "engine/ReadbackPlugin.hpp"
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

	[[nodiscard]] float depth(std::uint32_t x, std::uint32_t y) const
	{
		OP_CHECK(x < width && y < height &&
			"Requested depth texel out of bounds");

		return texels[std::size_t{ y } * texelsPerRow + x];
	}
};

// TODO: pick a customizable region, not just a single texel.
void pick_depth(entt::registry& registry)
{
	for (auto&& [entity, pickPosition, pickRay, depthImage, camera, projection,
		worldTransform] :
		registry.view<PickPosition, PickRay, DepthImage, Camera,
			PerspectiveProjection, WorldTransform>().each())
	{
		if (depthImage.width != camera.pixelViewport.width ||
			depthImage.height != camera.pixelViewport.height)
		{
			continue; // the image is from before a resize
		}

		const auto x = static_cast<std::uint32_t>(pickPosition.x);
		const auto y = static_cast<std::uint32_t>(pickPosition.y);

		const float depth = depthImage.depth(x, y);
		if (depth <= 0.0f)
		{
			continue; // nothing rasterized here
		}

		const glm::dmat4 clipToView = glm::inverse(glm::dmat4{
			projection.toMatrix(*camera.pixelViewport.aspectRatio()) });

		const glm::dvec3 viewPosition = picking::ndc_to_view(
			glm::dvec3{ picking::pixel_to_ndc(glm::uvec2{ x, y },
				camera.pixelViewport), depth },
			clipToView);

		const glm::dvec3 point{
			worldTransform.localToWorld * glm::dvec4{ viewPosition, 1.0 } };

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
void on_readback_depth_complete(entt::registry& renderRegistry,
	const ReadbackCompleteEvent& event)
{
	const auto* data =
		entt::any_cast<ReadbackDepthData>(&event.data);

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

	DepthImage image{
		.width = event.width,
		.height = event.height,
		.texelsPerRow =
			event.bytesPerRow / static_cast<std::uint32_t>(sizeof(float)),
	};
	image.texels.resize(event.bytes.size() / sizeof(float));
	std::memcpy(image.texels.data(), event.bytes.data(),
			image.texels.size() * sizeof(float));

	mainRegistry.emplace_or_replace<DepthImage>(cameraEntity,
		std::move(image));
}


} // anonymous namespace

void DepthPickingPlugin::require(Engine &engine)
{
	OP_REQUIRE_PLUGIN(DepthPickingPlugin, PickingPlugin);
	OP_REQUIRE_PLUGIN(DepthPickingPlugin, ReadbackPlugin);
}

void DepthPickingPlugin::build(Engine &engine)
{
	auto& renderRegistry = engine.registry<Render>();

	OP_ADD_SYSTEM(Main, PreUpdate, pick_depth).in<PickingSet>();

	// Triggered in Extract stage.
	renderRegistry.ctx().get<entt::dispatcher>()
		.sink<ReadbackCompleteEvent>()
		.connect<&on_readback_depth_complete>(renderRegistry);

	OP_ADD_SYSTEM(Render, Extract, readback_depth);
}

} // namespace engine