#pragma once

#include <vector>
#include <functional>
#include <memory>
#include <unordered_set>
#include <chrono>

#include <entt/entt.hpp>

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
		schedule<WorldTag, StageTag>().addSystem<Func>(label);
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

					auto t0 = std::chrono::high_resolution_clock::now();
					world.update(world);
					auto t1 = std::chrono::high_resolution_clock::now();
					double ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
					world.thread->lastFrameMs = ms;

					world.thread->worldFinished.release();
				}
			});
	}

	void run()
	{
		for (auto& pluginFinisher : pluginFinishers_)
		{
			pluginFinisher(*this);
		}

		constexpr entt::id_type mainId = entt::type_hash<Main>::value();

		int frameCount = 0;
		double mainAccMs = 0.0;
		double renderAccMs = 0.0;
		double extractAccMs = 0.0;
		while (isRunning_)
		{
			auto& main = worlds_.at(mainId);

			auto t0 = std::chrono::high_resolution_clock::now();
			main.update(main);
			auto t1 = std::chrono::high_resolution_clock::now();
			mainAccMs += std::chrono::duration<double, std::milli>(t1 - t0).count();

			for (auto& [id, world] : worlds_)
			{
				if (id == mainId)
				{
					continue;
				}

				if (world.thread)
				{
					world.thread->worldFinished.acquire();

					renderAccMs += world.thread->lastFrameMs;

					auto et0 = std::chrono::high_resolution_clock::now();
					if (world.extract)
					{
						world.extract(main.registry, world.registry);
					}
					auto et1 = std::chrono::high_resolution_clock::now();
					extractAccMs += std::chrono::duration<double, std::milli>(et1 - et0).count();

					if (++frameCount % 60 == 0)
					{
						OP_LOG_INFO("main: {:.2f} ms | render: {:.2f} ms | extract: {:.2f} ms",
							mainAccMs / 60.0, renderAccMs / 60.0, extractAccMs / 60.0);
						mainAccMs = 0.0;
						renderAccMs = 0.0;
						extractAccMs = 0.0;
					}

					world.thread->extractFinished.release();
				}
				else
				{
					auto et0 = std::chrono::high_resolution_clock::now();
					if (world.extract)
					{
						world.extract(main.registry, world.registry);
					}
					auto et1 = std::chrono::high_resolution_clock::now();
					extractAccMs += std::chrono::duration<double, std::milli>(et1 - et0).count();

					auto rt0 = std::chrono::high_resolution_clock::now();
					world.update(world);
					auto rt1 = std::chrono::high_resolution_clock::now();
					renderAccMs += std::chrono::duration<double, std::milli>(rt1 - rt0).count();

					if (++frameCount % 60 == 0)
					{
						OP_LOG_INFO("main: {:.2f} ms | render: {:.2f} ms | extract: {:.2f} ms",
							mainAccMs / 60.0, renderAccMs / 60.0, extractAccMs / 60.0);
						mainAccMs = 0.0;
						renderAccMs = 0.0;
						extractAccMs = 0.0;
					}
				}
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
