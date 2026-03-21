#pragma once

#include <vector>
#include <functional>
#include <memory>
#include <unordered_set>

#include <entt/entt.hpp>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

#include "core/Log.hpp"
#include "engine/World.hpp"
#include "engine/Plugin.hpp"

namespace engine
{

// World tag.
struct Main
{
};

// Stages.
struct PreStartup
{
};

struct Startup
{
};


struct PostStartup
{
};

struct First
{
};

struct Input
{
};

struct PreUpdate
{
};

struct Update
{
};

struct PostUpdate
{
};

struct Last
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

		addSchedule<Main, PreStartup>();
		addSchedule<Main, Startup>();
		addSchedule<Main, PostStartup>();
		addSchedule<Main, First>();
		addSchedule<Main, Input>();
		addSchedule<Main, PreUpdate>();
		addSchedule<Main, Update>();
		addSchedule<Main, PostUpdate>();
		addSchedule<Main, Last>();

		startupOrder<Main, PreStartup, Startup, PostStartup>();
		order<Main, First, Input, PreUpdate, Update, PostUpdate, Last>();

		auto& dispatcher = registry<Main>().ctx().emplace<entt::dispatcher>();

		dispatcher.sink<EngineExitEvent>()
			.connect<&Engine::onExit>(*this);

		addSystem<Main, Last, &dispatch_engine_exit>();
	}

	~Engine()
	{
		core::log_shutdown();
	}

	template<typename WorldTag>
	void addWorld()
	{
		auto& world = worlds_[entt::type_hash<WorldTag>::value()];
	}

	template<typename WorldTag>
	bool hasWorld() const
	{
		return worlds_.contains(entt::type_hash<WorldTag>::value());
	}

	template<typename WorldTag>
	World& world()
	{
		return worlds_.at(entt::type_hash<WorldTag>::value());
	}

	template<typename WorldTag>
	entt::registry& registry()
	{
		return worlds_.at(entt::type_hash<WorldTag>::value()).registry;
	}

	template<typename WorldTag, typename ScheduleTag>
	void addSchedule()
	{
		auto& world = worlds_.at(entt::type_hash<WorldTag>::value());
		
		world.schedules[entt::type_hash<ScheduleTag>::value()] = {};
	}

	template<typename WorldTag, typename ScheduleTag>
	Schedule& schedule()
	{
		auto& world = worlds_.at(entt::type_hash<WorldTag>::value());

		return world.schedules.at(entt::type_hash<ScheduleTag>::value());
	}


	template <typename WorldTag, typename... StartupStageTags>
	void startupOrder()
	{
		auto& world = worlds_.at(entt::type_hash<WorldTag>::value());

		world.startupOrder =
			{ entt::type_hash<StartupStageTags>::value()... };
	}

	template <typename WorldTag, typename... StageTags>
	void order()
	{
		auto& world = worlds_.at(entt::type_hash<WorldTag>::value());

		world.order = { entt::type_hash<StageTags>::value()... };
	}


	template<typename WorldTag, typename StageTag, auto Func>
	void addSystem(const char* label = nullptr)
	{
		schedule<WorldTag, StageTag>().template addSystem<Func>(label);
	}


	template<typename WorldTag>
	void setExtract(ExtractFn fn)
	{
		worlds_.at(entt::type_hash<WorldTag>::value()).extract =
			std::move(fn);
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

	template<Plugin P>
	bool hasPlugin() const
	{
		return plugins_.contains(entt::type_hash<P>::value());
	}

	template<typename WorldTag>
	void attachThread()
	{
		auto& world = worlds_.at(entt::type_hash<WorldTag>::value());

		world.thread = std::make_unique<WorldThread>();

		world.thread->thread = std::jthread(
			[&world](std::stop_token stop)
			{
				while (!stop.stop_requested())
				{
					world.thread->extractFinished.acquire();

					if (stop.stop_requested())
					{
						break;
					}

					world.update(world);

					world.thread->worldFinished.release();
				}
			});
	}

	void tick()
	{
		// Update Main world first.
		constexpr entt::id_type mainId = entt::type_hash<Main>::value();
		auto& main = worlds_.at(mainId);
		main.update(main);

		for (auto& [id, world] : worlds_)
		{
			if (id == mainId)
			{
				continue;
			}

			// Pipelined world, update happens in a separate thread.
			if (world.thread)
			{
				world.thread->worldFinished.acquire();

				if (world.extract)
				{
					world.extract(main.registry, world.registry);
				}

				world.thread->extractFinished.release();
			}
			// Non-pipelined world, update happens in main thread.
			else
			{
				if (world.extract)
				{
					world.extract(main.registry, world.registry);
				}

				world.update(world);
			}
		}
	}

	void run()
	{
		// Finish plugins.
		for (auto& pluginFinisher : pluginFinishers_)
		{
			pluginFinisher(*this);
		}

#ifdef __EMSCRIPTEN__
		// Engine must be heap-allocated (not a stack local) because
		// simulate_infinite_loop=true throws to stop the caller.
		emscripten_set_main_loop_arg(
			[](void* arg) { static_cast<Engine*>(arg)->tick(); },
			this, 0, true);
#else
		while (isRunning_)
		{
			tick();
		}
#endif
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
