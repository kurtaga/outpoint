#include "engine/RenderPlugin.hpp"

#include <span>

#include "graphics/WgpuInstance.hpp"
#include "graphics/Device.hpp"
#include "core/Assets.hpp"
#include "core/FileSystem.hpp"
#include "core/Time.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/Readbacks.hpp"
#include "graphics/TextureCache.hpp"
#include "graphics/ShaderSource.hpp"
#include "graphics/ShaderSourcePreprocessor.hpp"
#include "graphics/TracyWgpuProfiler.hpp"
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
	registry.ctx().get<graphics::CommandEncoder>() =
		registry.ctx().get<graphics::Device>()
			.createCommandEncoder({ .label = "frame" },
				registry.ctx().find<graphics::TracyWgpuProfiler>());
	// registry.ctx().get<RenderFrame>().count++;
}

void end_draw(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();

	wgpu::CommandBuffer commands = encoder.finish({ .label = "frame" });

	registry.ctx().get<graphics::Device>().submit({ &commands, 1 });

	if (auto* profiler = registry.ctx().find<graphics::TracyWgpuProfiler>())
	{
		profiler->collect();
	}
}

void sweep_texture_cache(entt::registry& registry)
{
	registry.ctx().get<graphics::TextureCache>().sweep();
}

// Runs after process_wgpu_events, which is what fires the map callbacks.
void collect_readbacks(entt::registry& registry)
{
	registry.ctx().get<graphics::Readbacks>().collect();
}

// Runs after end_draw, so the copies are already submitted. Mapping a buffer
// the pending commands still write to would be a validation error.
void map_readbacks(entt::registry& registry)
{
	registry.ctx().get<graphics::Readbacks>().map();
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
	graphics::DeviceDescriptor deviceDescriptor{
		// Subgroups required by GaussianSplattingPlugin.
		// .requiredFeatures = { wgpu::FeatureName::Subgroups },
	};

#if defined OP_ENABLE_TRACY
	graphics::TracyWgpuProfiler::configureDevice(deviceDescriptor);
#endif // OP_ENABLE_TRACY

	auto& device = engine.registry<Render>().ctx()
		.emplace<graphics::Device>(wgpuInstance, deviceDescriptor);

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

	engine.registry<Render>().ctx().emplace<graphics::Readbacks>(device);

#if defined OP_ENABLE_TRACY
	engine.registry<Render>().ctx()
		.emplace<graphics::TracyWgpuProfiler>(wgpuInstance, device);
#endif // OP_ENABLE_TRACY

	engine.registry<Render>().ctx().emplace<graphics::CommandEncoder>();

	OP_ADD_SYSTEM(Render, Extract, extract_shaders);

	OP_ADD_SYSTEM(Render, PreDraw, process_wgpu_events);
	OP_ADD_SYSTEM(Render, PreDraw, collect_readbacks);
	OP_ADD_SYSTEM(Render, PreDraw, begin_draw);
	OP_ADD_SYSTEM(Render, PostDraw, end_draw);
	OP_ADD_SYSTEM(Render, PostDraw, map_readbacks);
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