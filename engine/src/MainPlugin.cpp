#include "engine/MainPlugin.hpp"

#include "engine/Engine.hpp"

namespace engine
{

void MainPlugin::build(Engine& engine)
{
	// Create main world.
	engine.addWorld<Main>();

	engine.setStartupPhases<Main, PreStartup, Startup, PostStartup>();

	engine.setFramePhases<Main, PreUpdate, Update, PostUpdate>();

	auto& dispatcher = engine.registry<Main>().ctx()
		.emplace<entt::dispatcher>();

	dispatcher.sink<EngineStopEvent>().connect<&Engine::stop>(engine);
}

} // namespace engine