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

		glm::mat4 worldToViewLinearMatrix{ inverseRotation };

		valueBuffer.set(ViewGpu{
			.translationHigh = encodedPosition.high,
			.translationLow = encodedPosition.low,
			.worldToViewLinear = worldToViewLinearMatrix,
			.viewToClip = view.viewToClip,
			.forward = view.viewRotationToWorld[2] * -1.0f,
			.up = view.viewRotationToWorld[1],
			.nearPlane = view.nearPlane,
			.width = view.viewport.widthPixels(),
			.height = view.viewport.heightPixels(),
			.focalLengthPixels = {
				view.viewToClip[0][0] * view.viewport.width * 0.5f,
				view.viewToClip[1][1] * view.viewport.height * 0.5f,
			},
		});

		valueBuffer.flush(device);

		if (!registry.all_of<ViewBindGroupEntry>(entity))
		{
			registry.emplace<ViewBindGroupEntry>(entity, ViewBindGroupEntry{
				.bindGroupEntry = {
					.binding = 0,
					.buffer = static_cast<wgpu::Buffer>(valueBuffer),
					.offset = 0,
					.size = sizeof(ViewGpu),
				},
			});
		}
	}
}

// void prepare_view_bind_groups(entt::registry& registry)
// {
// 	auto& device = registry.ctx().get<graphics::Device>();
// 	auto& pipelineCache = registry.ctx().get<graphics::PipelineCache>();
//
// 	for (auto [entity, valueBuffer] :
// 		registry.view<graphics::ValueBuffer<ViewGpu>>().each())
// 	{
// 		if (registry.all_of<ViewBindGroup>(entity))
// 		{
// 			continue;
// 		}
//
// 		registry.emplace<ViewBindGroup>(entity,
// 			device.createBindGroup(graphics::BindGroupDescriptor{
// 				.label = type::label<ViewBindGroup>(),
// 				.layout = *pipelineCache.load(ViewBindGroup::LAYOUT),
// 				.entries = std::array{
// 					wgpu::BindGroupEntry{
// 						.binding = 0,
// 						.buffer = static_cast<wgpu::Buffer>(valueBuffer),
// 						.offset = 0,
// 						.size = sizeof(ViewGpu),
// 					}
// 				},
// 			}));
// 	}
// }

void prepare_view_targets(entt::registry& registry)
{
	auto& textureCache = registry.ctx().get<graphics::TextureCache>();

	for (auto [entity, view] : registry.view<View>().each())
	{
		if (view.viewport.isEmpty())
		{
			continue;
		}

		auto& colorTargets = registry.get_or_emplace<ViewColorTargets>(entity);

		colorTargets.clearColor = view.clearColor;
		colorTargets.shouldClear = true;

		graphics::TextureKey colorKey{
			.usage = wgpu::TextureUsage::RenderAttachment |
				wgpu::TextureUsage::TextureBinding,
			.width = view.viewport.widthPixels(),
			.height = view.viewport.heightPixels(),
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
				.width = view.viewport.widthPixels(),
				.height = view.viewport.heightPixels(),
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
	OP_ADD_SYSTEM(Render, Prepare, prepare_view_buffers);
	// engine.addSystem<Render, Prepare>(prepare_view_bind_groups);
	OP_ADD_SYSTEM(Render, Prepare, prepare_view_targets);
}

} // namespace engine