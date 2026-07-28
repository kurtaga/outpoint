#include "engine/RenderPlugin.hpp"

#include <span>

#include "graphics/WgpuInstance.hpp"
#include "graphics/Device.hpp"
// #include "graphics/ShaderModule.hpp"
#include "core/Assets.hpp"
#include "core/FileSystem.hpp"
#include "engine/Engine.hpp"
#include "engine/FileSystemPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/TextureCache.hpp"
#include "graphics/ShaderLoader.hpp"
#include "graphics/GpuProfiler.hpp"

namespace engine
{

namespace // anonymous
{

void process_wgpu_events(entt::registry& registry)
{
	registry.ctx().get<graphics::WgpuInstance>().processEvents();
}

void begin_draw(entt::registry& registry)
{
	auto& draw = registry.ctx().get<DrawContext>();

	draw.encoder = registry.ctx().get<graphics::Device>()
		.createCommandEncoder({ .label = "draw" });
	draw.profiler = registry.ctx().find<graphics::GpuProfiler>();
	draw.frameIndex++;

	if (draw.profiler)
	{
		draw.profiler->beginFrame();
	}
}

void end_draw(entt::registry& registry)
{
	auto& draw = registry.ctx().get<DrawContext>();

	// Resolve timestamps into the encoder before it is finished.
	if (draw.profiler)
	{
		draw.profiler->resolveTimestamps(draw.encoder);
	}

	wgpu::CommandBuffer commands = draw.encoder.finish({ .label = "draw" });

	registry.ctx().get<graphics::Device>().submit({ &commands, 1 });

	if (draw.profiler)
	{
		draw.profiler->finishFrame(
			[](std::span<const graphics::PassTiming>) {});
	}
}

void sweep_texture_cache(entt::registry& registry)
{
	registry.ctx().get<graphics::TextureCache>().sweep();
}

} // anonymous namespace

void RenderPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(RenderPlugin, MainPlugin);
	OP_REQUIRE_PLUGIN(RenderPlugin, FileSystemPlugin);
}

void RenderPlugin::build(Engine& engine)
{
	engine.addWorld<Render>();

	engine.setStartupSchedules<Render, PreStartup, Startup, PostStartup>();
	engine.setFrameSchedules<Render, Extract, Prepare, PreDraw, Draw, PostDraw>();

	entt::registry& renderRegistry = engine.registry<Render>();

	renderRegistry.ctx().emplace<entt::dispatcher>();

	auto& wgpuInstance = renderRegistry.ctx().emplace<graphics::WgpuInstance>();

	// FIXME: (issue #3) dropped compatible surface heuristic
	// for adapter selection due to additional complexity it introduces.
	// On single GPU devices there should be no difference,
	// while multi GPU environments could cause issues.
	// TODO: each plugin should opt in the requirements it needs,
	// instead of it being centralized and hardcoded like it is now.
	// TODO: profiling requires quantization toggle off as well,
	// which introduces security risks (but its profile-only-build anyway?).
	auto& device = renderRegistry.ctx().emplace<graphics::Device>(wgpuInstance,
		graphics::DeviceDescriptor{
			// Subgroups required by GaussianSplattingPlugin.
			.requiredFeatures = { wgpu::FeatureName::Subgroups },
			// TimestampQuery is used by GpuProfiler when GPU timing is driven.
			.optionalFeatures = { wgpu::FeatureName::TimestampQuery },
		});

	auto& fileSystem = engine.registry<Main>().ctx().get<core::FileSystem>();

	auto& shaderAssets =
		renderRegistry.ctx().emplace<core::Assets<graphics::ShaderLoader>>(
			graphics::ShaderLoader{ fileSystem });

	renderRegistry.ctx().emplace<graphics::PipelineCache>(device, shaderAssets);

	renderRegistry.ctx().emplace<graphics::TextureCache>(device);

#ifdef OP_ENABLE_TRACY
		renderRegistry.ctx().emplace<graphics::GpuProfiler>(device);
#endif

	renderRegistry.ctx().emplace<DrawContext>();

	OP_ADD_SYSTEM(Render, PreDraw, process_wgpu_events);
	OP_ADD_SYSTEM(Render, PreDraw, begin_draw);
	OP_ADD_SYSTEM(Render, PostDraw, end_draw);
	OP_ADD_SYSTEM(Render, PostDraw, sweep_texture_cache);
}

} // namespace engine