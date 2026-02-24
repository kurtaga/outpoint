#pragma once

#include <array>
#include <vector>
#include <functional>
#include <unordered_set>

#include <entt/entt.hpp>

#include "engine/World.hpp"
#include "engine/Plugin.hpp"
#include "core/Log.hpp"

namespace engine
{

// World tag.
struct Main
{
};

struct EngineExitEvent
{
};

namespace // anonymous
{

void dispatch_engine_exit(entt::dispatcher& dispatcher)
{
	dispatcher.update<EngineExitEvent>();
}

} // anonymous namespace

class Engine
{
public:
	Engine()
	{
		core::log_init();

		addWorld<Main>();

		world<Main>().addSchedule<PreStartup>();
		world<Main>().addSchedule<Startup>();
		world<Main>().addSchedule<PostStartup>();
		world<Main>().addSchedule<First>();
		world<Main>().addSchedule<Input>();
		world<Main>().addSchedule<PreUpdate>();
		world<Main>().addSchedule<Update>();
		world<Main>().addSchedule<PostUpdate>();
		world<Main>().addSchedule<Last>();

		world<Main>().registry().ctx().get<entt::dispatcher>()
			.sink<EngineExitEvent>().connect<&Engine::onExit>(*this);

		world<Main>().schedule<Last>().addSystem<&dispatch_engine_exit>();
	}

	~Engine()
	{
		core::log_shutdown();
	}

	template<typename WorldTag>
	void addWorld()
	{
		worlds_[entt::type_hash<WorldTag>::value()] = {};
	}

	template<typename WorldTag>
	[[nodiscard]] World& world()
	{
		return worlds_.at(entt::type_hash<WorldTag>::value());
	}

	template<Plugin P>
	Engine& addPlugin(P plugin)
	{
		plugins_.insert(entt::type_hash<P>::value());

		if constexpr (requires { plugin.require(*this); })
		{
			plugin.require(*this);
		}

		plugin.build(*this);

		if constexpr (requires { plugin.finish(*this); })
		{
			pluginFinishers_.push_back(
				[plugin = std::move(plugin)](Engine& engine) mutable
				{
					plugin.finish(engine);
				});
		}

		return *this;
	}

	template<typename WorldTag>
	bool hasWorld() const
	{
		return worlds_.contains(entt::type_hash<WorldTag>::value());
	}

	template<Plugin P>
	bool hasPlugin() const
	{
		return plugins_.contains(entt::type_hash<P>::value());
	}

	void run()
	{
		for (auto& pluginFinisher : pluginFinishers_)
		{
			pluginFinisher(*this);
		}

		for (auto& [id, world] : worlds_)
		{
			world.runStartup();
		}

		while (isRunning_)
		{
			world<Main>().runFrame();

			for (auto& [id, subWorld] : worlds_)
			{
				if (id == entt::type_hash<Main>::value())
				{
					continue; // not a sub world
				}

				subWorld.runExtract(world<Main>().registry());

				subWorld.runFrame();
			}
		}
	}

	void onExit(EngineExitEvent event)
	{
		isRunning_ = false;
	}

private:
	bool isRunning_ = true;

	std::unordered_map<entt::id_type, World> worlds_;

	std::unordered_set<entt::id_type> plugins_;
	std::vector<std::function<void(Engine&)>> pluginFinishers_;
};

} // namespace engine
