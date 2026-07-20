#include "engine/RenderPlugin.hpp"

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

namespace engine
{

namespace systems
{

void end_draw(entt::registry& registry)
{
	auto& draw = registry.ctx().get<DrawContext>();

	wgpu::CommandBuffer commands = draw.encoder.finish({ .label = "draw" });

	registry.ctx().get<graphics::Device>().submit({ &commands, 1 });
}

} // namespace systems

namespace // anonymous
{

void process_events(entt::registry& registry)
{
	registry.ctx().get<graphics::WgpuInstance>().processEvents();
}

void begin_draw(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& draw = registry.ctx().get<DrawContext>();

	draw.encoder = device.createCommandEncoder({ .label = "draw" });
	draw.frameIndex++;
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

	engine.setStartupPhases<Render, PreStartup, Startup, PostStartup>();
	engine.setFramePhases<Render, Extract, Prepare, PreDraw, Draw, PostDraw>();

	entt::registry& renderRegistry = engine.registry<Render>();

	auto& wgpuInstance = renderRegistry.ctx().emplace<graphics::WgpuInstance>();

	// FIXME: (issue #3) dropped compatible surface heuristic
	// for adapter selection due to additional complexity it introduces.
	// On single GPU devices there should be no difference,
	// while multi GPU environments could cause issues.
	// TODO: each plugin should opt in the requirements it needs,
	// instead of it being centralized and hardcoded like it is now.
	auto& device = renderRegistry.ctx().emplace<graphics::Device>(wgpuInstance,
		graphics::DeviceDescriptor{
			// Subgroups required by GaussianSplattingPlugin.
			.requiredFeatures = { wgpu::FeatureName::Subgroups },
			// TimestampQuery required by GpuMetricsPlugin.
			.optionalFeatures = { wgpu::FeatureName::TimestampQuery },
		});

	auto& fileSystem = engine.registry<Main>().ctx().get<core::FileSystem>();

	auto& shaderAssets =
		renderRegistry.ctx().emplace<core::Assets<graphics::ShaderLoader>>(
			graphics::ShaderLoader{ fileSystem });

	renderRegistry.ctx().emplace<graphics::PipelineCache>(device, shaderAssets);

	renderRegistry.ctx().emplace<graphics::TextureCache>(device);

	renderRegistry.ctx().emplace<DrawContext>();

	engine.addSystem<Render, PreDraw>(process_events);
	engine.addSystem<Render, PreDraw>(begin_draw);
	engine.addSystem<Render, PostDraw>(systems::end_draw);
	engine.addSystem<Render, PostDraw>(sweep_texture_cache);
}

} // namespace engine