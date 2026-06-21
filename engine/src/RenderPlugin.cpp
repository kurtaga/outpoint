#include "engine/RenderPlugin.hpp"

#include <filesystem>
#include <memory>

#include "renderer/WgpuInstance.hpp"
#include "renderer/Device.hpp"
#include "renderer/ShaderSource.hpp"
// #include "renderer/ShaderModule.hpp"
#include "engine/Engine.hpp"
#include "engine/Assets.hpp"
#include "engine/MainPlugin.hpp"
#include "renderer/PipelineCache.hpp"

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

	auto& wgpuInstance = renderRegistry.ctx().emplace<renderer::WgpuInstance>();

	// FIXME: dropped compatible surface heuristic for adapter selection
	// due to additional complexity it introduces.
	// On single GPU devices there should be no difference,
	// while multi GPU environments could cause issues.
	auto& device = renderRegistry.ctx().emplace<renderer::Device>(wgpuInstance);

	renderRegistry.ctx().emplace<renderer::PipelineCache>(device);
	
	renderRegistry.ctx().emplace<Assets<renderer::ShaderSource>>(
		[](const std::filesystem::path& path)
		{
			return std::make_shared<renderer::ShaderSource>(
				renderer::shader::loadFromFile(path));
		});
}

} // namespace engine
