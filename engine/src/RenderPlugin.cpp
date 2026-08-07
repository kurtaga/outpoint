#include "engine/RenderPlugin.hpp"

#include <span>

#include "graphics/WgpuInstance.hpp"
#include "graphics/Device.hpp"
#include "core/Assets.hpp"
#include "core/FileSystem.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/TextureCache.hpp"
#include "graphics/ShaderSource.hpp"
#include "graphics/ShaderSourcePreprocessor.hpp"
#include "graphics/GpuProfiler.hpp"
#include "engine/Engine.hpp"
#include "engine/FileSystemPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/ExtractPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void extract_shaders(entt::registry& renderRegistry)
{
	entt::registry& mainRegistry = renderRegistry.ctx().get<MainRegistry>();

	for (const auto& [uri, shaderSource] :
	     mainRegistry.ctx().get<core::Assets<graphics::ShaderSourceLoader>>()
	     .persistent())
	{
		renderRegistry.ctx().get<graphics::PipelineCache>()
			.setShaderSource(uri, *shaderSource);
	}
}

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
	draw.drawFrameCount++;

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

namespace shader_source
{

void load(entt::registry& registry, const std::string& uri)
{
	auto& shaderSourceAssets =
			registry.ctx().get<core::Assets<graphics::ShaderSourceLoader>>();

	// Assets::loadPersistent must be used, so we can iterate
	// all shaders in extract_shaders.
	graphics::shader_source::walk_includes(uri,
			[&shaderSourceAssets](const std::string& includeUri) ->
			std::string_view
			{
				return shaderSourceAssets.loadPersistent(includeUri)->code;
			});
}

} // namespace shader_source

void RenderPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(RenderPlugin, FileSystemPlugin);
}

void RenderPlugin::build(Engine& engine)
{
	engine.addWorld<Render>();

	engine.setStartupSchedules<Render, PreStartup, Startup, PostStartup>();
	engine.setFrameSchedules<Render,
		Extract, Prepare, PreDraw, Draw, PostDraw>();

	engine.addPlugin(ExtractPlugin{});

	engine.registry<Render>().ctx().emplace<entt::dispatcher>();

	auto& wgpuInstance =
		engine.registry<Render>().ctx().emplace<graphics::WgpuInstance>();

	// FIXME: (issue #3) dropped compatible surface heuristic
	// for adapter selection due to additional complexity it introduces.
	// On single GPU devices there should be no difference,
	// while multi GPU environments could cause issues.
	// TODO: each plugin should opt in the requirements it needs,
	// instead of it being centralized and hardcoded like it is now.
	// TODO: profiling requires quantization toggle off as well,
	// which introduces security risks (but its profile-only-build anyway?).
	auto& device = engine.registry<Render>().ctx()
		.emplace<graphics::Device>(wgpuInstance, graphics::DeviceDescriptor{
			// Subgroups required by GaussianSplattingPlugin.
			.requiredFeatures = { wgpu::FeatureName::Subgroups },
			// TimestampQuery is used by GpuProfiler when GPU timing is driven.
			.optionalFeatures = { wgpu::FeatureName::TimestampQuery },
		});

	// NOTE: ShaderSource assets must live in Main world,
	// as accessing core::FileSystem from both Main and Render world
	// is not thread safe.
	// For this reason any shader used in render world must be
	// first loaded in Main world.
	// extract_shaders system then copies ShaderSource into the
	// Render world (PipelineCache).
	// It copies to keep the two worlds independent, preventing
	// any race conditions that might happen later if hot-reloading comes.
	auto& fileSystem = engine.registry<Main>().ctx().get<core::FileSystem>();
	engine.registry<Main>().ctx()
		.emplace<core::Assets<graphics::ShaderSourceLoader>>(
			graphics::ShaderSourceLoader{ fileSystem });

	engine.registry<Render>().ctx().emplace<graphics::PipelineCache>(device);

	engine.registry<Render>().ctx().emplace<graphics::TextureCache>(device);

#ifdef OP_ENABLE_TRACY
		engine.registry<Render>().ctx().emplace<graphics::GpuProfiler>(device);
#endif

	engine.registry<Render>().ctx().emplace<DrawContext>();

	OP_ADD_SYSTEM(Render, Extract, extract_shaders);

	OP_ADD_SYSTEM(Render, PreDraw, process_wgpu_events);
	OP_ADD_SYSTEM(Render, PreDraw, begin_draw);
	OP_ADD_SYSTEM(Render, PostDraw, end_draw);
	OP_ADD_SYSTEM(Render, PostDraw, sweep_texture_cache);
}

void load_shader_sources(Engine& engine, const std::string& uri)
{
	auto& shaderSourceAssets = engine.registry<Main>().ctx()
		.get<core::Assets<graphics::ShaderSourceLoader>>();

	// loadPersistent's caching is the side effect that actually loads the
	// graph; walk_includes just drives it over the root and every #include.
	graphics::shader_source::walk_includes(uri,
		[&shaderSourceAssets](const std::string& includeUri) -> std::string_view
		{ return shaderSourceAssets.loadPersistent(includeUri)->code; });
}

} // namespace engine