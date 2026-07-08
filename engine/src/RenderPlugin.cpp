#include "engine/RenderPlugin.hpp"

#include "graphics/WgpuInstance.hpp"
#include "graphics/Device.hpp"
// #include "graphics/ShaderModule.hpp"
#include "core/FileSystem.hpp"
#include "engine/Assets.hpp"
#include "engine/Engine.hpp"
#include "engine/FileSystemPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/TextureCache.hpp"
#include "graphics/WgslPreprocessor.hpp"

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

graphics::ShaderModuleKey ShaderModuleKeyLoader::operator()(
	std::string_view uri) const
{
	std::string code = graphics::wgsl::preprocess(uri, fileSystem);
	const std::size_t hash = std::hash<std::string_view>{}(code);

	return graphics::ShaderModuleKey{
		.code = std::move(code),
		.hash = hash,
	};
}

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

	// FIXME: dropped compatible surface heuristic for adapter selection
	// due to additional complexity it introduces.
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

	renderRegistry.ctx().emplace<graphics::PipelineCache>(device);

	renderRegistry.ctx().emplace<graphics::TextureCache>(device);

	auto& fileSystem = engine.registry<Main>().ctx().get<core::FileSystem>();

	renderRegistry.ctx().emplace<Assets<ShaderModuleKeyLoader>>(
		ShaderModuleKeyLoader{ .fileSystem = fileSystem });

	renderRegistry.ctx().emplace<DrawContext>();

	engine.addSystem<Render, PreDraw>(process_events);
	engine.addSystem<Render, PreDraw>(begin_draw);
	engine.addSystem<Render, PostDraw>(systems::end_draw);
	engine.addSystem<Render, PostDraw>(sweep_texture_cache);
}

} // namespace engine