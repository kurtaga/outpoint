#pragma once

namespace engine
{

struct CameraPlugin
{
	void build(Engine& engine)
	{
		engine.addSystem<Stage::Extract>([&]()
			{
			});

		engine.addSystem<Stage::Prepare>([&]()
			{
			});
	}
};

} // namespace engine
