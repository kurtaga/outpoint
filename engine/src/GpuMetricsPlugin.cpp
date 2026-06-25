#include "engine/GpuMetricsPlugin.hpp"

#include <span>

#include "core/Log.hpp"
#include "graphics/Device.hpp"
#include "graphics/GpuProfiler.hpp"
#include "engine/Engine.hpp"
#include "engine/Plugin.hpp"
#include "engine/RenderPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void begin_frame(entt::registry& registry)
{
	registry.ctx().get<graphics::GpuProfiler>().beginFrame();
}

void resolve(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<DrawContext>().encoder;
	registry.ctx().get<graphics::GpuProfiler>().resolveTimestamps(encoder);
}

// TODO: currently we just log timings.
// Later we should keep moving window averages, add Gui, etc.
void report_timings(entt::registry& registry)
{
	registry.ctx().get<graphics::GpuProfiler>().finishFrame(
		[](std::span<const graphics::PassTiming> timings)
		{
			for (const graphics::PassTiming& timing : timings)
			{
				OP_LOG_TRACE("Gpu pass '{}': {} ms",
					timing.label, timing.durationMs);
			}
		});
}

} // anonymous namespace

void GpuMetricsPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(GpuMetricsPlugin, RenderPlugin);
}

void GpuMetricsPlugin::build(Engine& engine)
{
	entt::registry& renderRegistry = engine.registry<Render>();

	auto& device = renderRegistry.ctx().get<graphics::Device>();
	renderRegistry.ctx().emplace<graphics::GpuProfiler>(device);

	engine.addSystem<Render, PreDraw>(begin_frame);
	engine.addSystem<Render, PostDraw>(resolve).before(systems::submit_draw);
	engine.addSystem<Render, PostDraw>(report_timings);
}

} // namespace engine