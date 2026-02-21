#include "engine/TimePlugin.hpp"

#include "core/Timer.hpp"

namespace engine
{

namespace // anonymous
{

void tick(World& main)
{
	main.registry().ctx().get<core::Timer>().tick();
}

} // anonymous namespace

void TimePlugin::build(Engine& engine)
{
	engine.main().registry().ctx().emplace<core::Timer>();

	engine.scheduler().addSystem<Stage::Input>([&engine]()
		{
			tick(engine.main());
		});
}

} // namespace engine
