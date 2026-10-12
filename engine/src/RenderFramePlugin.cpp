#include "engine/RenderFramePlugin.hpp"

#include "core/Time.hpp"
#include "graphics/ValueBuffer.hpp"
#include "engine/Engine.hpp"
#include "engine/FramePlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void extract_frame(entt::registry& registry)
{
	entt::registry& mainRegistry = registry.ctx().get<MainRegistry>();

	const auto& time = mainRegistry.ctx().get<core::Time>();
	auto& renderFrame = registry.ctx().get<RenderFrame>();

	renderFrame.elapsedSec = time.elapsedSec();
	renderFrame.deltaSec = time.deltaSec();
	renderFrame.count = mainRegistry.ctx().get<Frame>().count;
}

// TODO: currently not wrapping elapsed time.
void prepare_render_frame_buffer(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& renderFrame = registry.ctx().get<RenderFrame>();
	auto& valueBuffer =
		registry.ctx().get<graphics::ValueBuffer<RenderFrameGpu>>();

	valueBuffer.set(RenderFrameGpu{
		// TODO: wrap.
		.wrappedElapsedSec = static_cast<float>(renderFrame.elapsedSec),
		.deltaSec = static_cast<float>(renderFrame.deltaSec),
		.count = static_cast<uint32_t>(renderFrame.count),
	});

	valueBuffer.flush(device);

	if (!registry.ctx().contains<RenderFrameBindGroupEntry>())
	{
		registry.ctx().emplace<RenderFrameBindGroupEntry>(
			RenderFrameBindGroupEntry{
				.bindGroupEntry = {
					.binding = RenderFrameBindGroupEntry::LAYOUT.binding,
					.buffer = static_cast<wgpu::Buffer>(valueBuffer),
					.offset = 0,
					.size = sizeof(RenderFrameGpu),
				},
			});
	}
}

} // anonymous namespace

void RenderFramePlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(RenderFramePlugin, FramePlugin);
	OP_REQUIRE_PLUGIN(RenderFramePlugin, ExtractPlugin);
}

void RenderFramePlugin::build(Engine& engine)
{
	engine.registry<Render>().ctx().emplace<RenderFrame>();
	engine.registry<Render>().ctx()
	  .emplace<graphics::ValueBuffer<RenderFrameGpu>>(
			  graphics::ValueBufferDescriptor{ .label = "render_frame" });

	OP_ADD_SYSTEM(Render, Extract, extract_frame);
	OP_ADD_SYSTEM(Render, Prepare, prepare_render_frame_buffer);
}

} // namespace engine