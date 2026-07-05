#include "engine/ViewPlugin.hpp"

#include <array>

#include <glm/gtc/matrix_transform.hpp>
#include <webgpu/webgpu_cpp.h>

#include "graphics/Device.hpp"
#include "graphics/ValueBuffer.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/TextureCache.hpp"
#include "engine/Engine.hpp"
#include "engine/Type.hpp"
#include "engine/RenderPlugin.hpp"
#include "math/DoubleFloat.hpp"

namespace engine
{

namespace // anonymous
{

void prepare_view_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();

	for (auto [entity, view] : registry.view<View>().each())
	{
		auto& valueBuffer =
			registry.get_or_emplace<graphics::ValueBuffer<ViewGpu>>(
				entity, graphics::ValueBufferDescriptor{ .label = "view" });

	const math::DoubleFloat<3> encodedPosition{ view.position };

		const glm::mat3 inverseRotation =
			glm::transpose(view.viewRotationToWorld);

		glm::mat4 worldToViewRotationMatrix{ inverseRotation };

		valueBuffer.set(ViewGpu{
			.positionHigh = encodedPosition.high,
			.positionLow = encodedPosition.low,
			.worldToViewRotation = worldToViewRotationMatrix,
			.viewToClip = view.viewToClip,
			.forward = view.viewRotationToWorld[2] * -1.0f,
			.up = view.viewRotationToWorld[1],
			.nearPlane = view.nearPlane,
			.farPlane = view.farPlane,
			.width = static_cast<uint32_t>(view.viewport.width),
			.height = static_cast<uint32_t>(view.viewport.height),
			.focalLengthPixels = {
				view.viewToClip[0][0] *
					static_cast<float>(view.viewport.width) * 0.5f,
				view.viewToClip[1][1] *
					static_cast<float>(view.viewport.height) * 0.5f,
			},
		});

		valueBuffer.flush(device);
	}
}

void prepare_view_bind_groups(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();

	for (auto [entity, valueBuffer] :
		registry.view<graphics::ValueBuffer<ViewGpu>>().each())
	{
		if (registry.all_of<ViewBindGroup>(entity))
		{
			continue;
		}

		registry.emplace<ViewBindGroup>(entity,
			device.createBindGroup(graphics::BindGroupDescriptor{
				.label = type::label<ViewBindGroup>(),
				.layout = *pipelineCache.load(ViewBindGroup::LAYOUT),
				.entries = std::array{
					wgpu::BindGroupEntry{
						.binding = 0,
						.buffer = static_cast<wgpu::Buffer>(valueBuffer),
						.offset = 0,
						.size = sizeof(ViewGpu),
					}
				},
			}));
	}
}

void prepare_view_targets(entt::registry& registry)
{
	auto& textureCache = registry.ctx().get<graphics::TextureCache>();

	for (auto [entity, view] : registry.view<View>().each())
	{
		const auto width =
			static_cast<uint32_t>(std::round(view.viewport.width));
		const auto height =
			 static_cast<uint32_t>(std::round(view.viewport.height));
		if (width == 0 || height == 0)
		{
			continue;
		}

		auto& colorTargets = registry.get_or_emplace<ViewColorTargets>(entity);
		graphics::TextureKey colorKey{
			.usage = wgpu::TextureUsage::RenderAttachment |
				wgpu::TextureUsage::TextureBinding,
			.width = width,
			.height = height,
			.depthOrArrayLayers = 1,
			.format = ViewColorTargets::FORMAT,
		};
		// Distinct labels give the two targets distinct keys,
		// so each is its own cache bucket and their
		// identities are stable regardless of acquire order.
		colorKey.label = "view_color_target_a";
		colorTargets.cachedTextures[0] = textureCache.acquire(colorKey);
		colorKey.label = "view_color_target_b";
		colorTargets.cachedTextures[1] = textureCache.acquire(colorKey);

		registry.emplace_or_replace<ViewDepthTarget>(entity, ViewDepthTarget{
			.cachedTexture = textureCache.acquire({
				.label = "view_depth_target",
				.usage = wgpu::TextureUsage::RenderAttachment |
					wgpu::TextureUsage::TextureBinding,
				.width = width,
				.height = height,
				.depthOrArrayLayers = 1,
				.format = ViewDepthTarget::FORMAT,
			}),
		});
	}
}

} // anonymous namespace

void ViewPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(ViewPlugin, RenderPlugin);
}

void ViewPlugin::build(Engine& engine)
{
	engine.addSystem<Render, Prepare>(prepare_view_buffers);
	engine.addSystem<Render, Prepare>(prepare_view_bind_groups);
	engine.addSystem<Render, Prepare>(prepare_view_targets);
}

} // namespace engine