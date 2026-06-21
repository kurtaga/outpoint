#include "engine/RenderPlugin.hpp"

#include <filesystem>
#include <memory>
#include <string>

#include "graphics/WgpuInstance.hpp"
#include "graphics/Device.hpp"
#include "graphics/Descriptors.hpp"
#include "graphics/Wgsl.hpp"
// #include "graphics/ShaderModule.hpp"
#include "engine/Engine.hpp"
#include "engine/Assets.hpp"
#include "engine/MainPlugin.hpp"
#include "graphics/PipelineCache.hpp"

namespace engine
{

void RenderPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(RenderPlugin, MainPlugin);
}

void RenderPlugin::build(Engine& engine)
{
	engine.addWorld<Render>();

	engine.setStartupPhases<Render, PreStartup, Startup, PostStartup>();
	engine.setFramePhases<Render, Extract, Prepare, Queue, Draw, Present>();

	entt::registry& renderRegistry = engine.registry<Render>();

	auto& wgpuInstance = renderRegistry.ctx().emplace<graphics::WgpuInstance>();

	// FIXME: dropped compatible surface heuristic for adapter selection
	// due to additional complexity it introduces.
	// On single GPU devices there should be no difference,
	// while multi GPU environments could cause issues.
	auto& device = renderRegistry.ctx().emplace<graphics::Device>(wgpuInstance);

	renderRegistry.ctx().emplace<graphics::PipelineCache>(device);
	
	renderRegistry.ctx().emplace<Assets<graphics::ShaderSourceDescriptor>>(
		[](const std::filesystem::path& path)
		{
			return std::make_shared<graphics::ShaderSourceDescriptor>(
				graphics::ShaderSourceDescriptor{
					.code = graphics::wgsl::loadFromFile(path),
				});
		});
}

} // namespace engine
