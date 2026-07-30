#pragma once

#include <functional>
#include <algorithm>
#include <string>
#include <tracy/Tracy.hpp>

#include "core/Assert.hpp"
#include "core/Log.hpp"
#include "engine/World.hpp"
#include "engine/Plugin.hpp"
#include "engine/Type.hpp"

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

// Use inside a plugin's require(Engine& engine).
// NOTE: this macro assumes the parameter is named "engine".
#define OP_REQUIRE_PLUGIN(Self, Required) \
	do \
	{ \
		OP_CHECK(engine.hasPlugin<Required>() && \
			#Self " requires " #Required); \
		OP_LOG_DEBUG("{} requires {}", ::engine::type::label<Self>(), \
			::engine::type::label<Required>()); \
	} while (0)
// OP_CHECK captures the expression at compile time
// and never evaluates runtime values.
// That is why type::label<Type>() cannot be used in there.

// NOTE: this macro assumes the parameter is named "engine".
#define OP_ADD_SYSTEM(World, ScheduleTag, fn) \
	engine.addSystem<World, ScheduleTag>(fn).label(#fn)

namespace engine
{

// Engine is a god-object on purpose.
class Engine
{
public:
	Engine()
	{
		core::log_init();
	}

	~Engine()
	{
		core::log_shutdown();
	}

	template<typename WorldTag>
	Engine& addWorld()
	{
		const auto id = type::id<WorldTag>();

		if (worlds_.try_emplace(id,
			std::string(type::label<WorldTag>())).second)
		{
			worldOrder_.push_back(id);
		}

		OP_LOG_DEBUG("added world: {}", type::label<WorldTag>());

		return *this;
	}

	template<typename WorldTag>
	[[nodiscard]] bool hasWorld() const
	{
		return worlds_.contains(type::id<WorldTag>());
	}

	template<typename WorldTag>
	[[nodiscard]] World& world()
	{
		return worlds_.at(type::id<WorldTag>());
	}

	template<typename WorldTag>
	[[nodiscard]] entt::registry& registry()
	{
		return world<WorldTag>().registry;
	}

	template<typename WorldTag, typename... ScheduleTags>
	void setStartupSchedules()
	{
		(world<WorldTag>().schedules.try_emplace(
			type::id<ScheduleTags>(),
			std::string(type::label<ScheduleTags>())), ...);

		world<WorldTag>().startupOrder = { type::id<ScheduleTags>()... };

		OP_LOG_DEBUG("set startup schedules for world {}:",
			type::label<WorldTag>());
		std::size_t index = 0;
		for (auto label : { type::label<ScheduleTags>()... })
		{
			OP_LOG_DEBUG("{} {}", index++, label);
		}
	}

	template<typename WorldTag, typename... ScheduleTags>
	void setFrameSchedules()
	{
		(world<WorldTag>().schedules.try_emplace(
			type::id<ScheduleTags>(),
			std::string(type::label<ScheduleTags>())), ...);

		world<WorldTag>().frameOrder = { type::id<ScheduleTags>()... };

		OP_LOG_DEBUG("set frame schedules for world {}:", type::label<WorldTag>());
		std::size_t index = 0;
		for (auto label : { type::label<ScheduleTags>()... })
		{
			OP_LOG_DEBUG("{} {}", index++, label);
		}
	}

	template<typename WorldTag, typename ScheduleTag>
	SystemBuilder addSystem(RunFn run)
	{
		const SystemBuilder builder =
				world<WorldTag>().schedules.at(type::id<ScheduleTag>())
					.addSystem(run);

		// TODO: would be nice if label of the system would
		// somehow be displayed here as welly.
		OP_LOG_DEBUG("added system to schedule {} in world {}",
				type::label<ScheduleTag>(), type::label<WorldTag>());

		return builder;
	}

	template<Plugin PluginType>
	Engine& addPlugin(PluginType plugin)
	{
		AnyPlugin& any = plugins_.emplace_back(std::move(plugin));

		OP_LOG_DEBUG("added plugin: {}", type::label<PluginType>());

		any.require(*this);
		any.build(*this);

		OP_LOG_DEBUG("built plugin: {}", type::label<PluginType>());

		return *this;
	}

	template<Plugin PluginType>
	[[nodiscard]] bool hasPlugin() const
	{
		const auto id = type::id<PluginType>();

		return std::ranges::any_of(plugins_,
			[id](const AnyPlugin& plugin)
			{
				return plugin.id() == id;
			});
	}
	
	// One iteration of the main loop: advance the Main (source) world, then each
	// extract-target world in order. Factored out so the web build can drive it
	// from emscripten_set_main_loop instead of a blocking while-loop.
	void tick()
	{
		// The first world added (Main) is the source others extract from.
		worlds_.at(worldOrder_.front()).update();

		for (std::size_t i = 1; i < worldOrder_.size(); i++)
		{
			worlds_.at(worldOrder_[i]).update();
		}

		FrameMark; // Tracy
	}

	void run()
	{
		// Finish plugins.
		for (AnyPlugin& plugin : plugins_)
		{
			if (plugin.hasFinish())
			{
				plugin.finish(*this);

				OP_LOG_DEBUG("finished plugin: {}", plugin.label());
			}
		}

		isRunning_ = true;

		OP_LOG_DEBUG("main loop running");
#ifdef __EMSCRIPTEN__
		// The browser owns the event loop: register the per-frame callback and
		// return. The Engine MUST outlive the loop (the callback holds `this`),
		// so the caller keeps it alive (e.g. a static/heap Engine).
		emscripten_set_main_loop_arg(
			[](void* self) { static_cast<Engine*>(self)->tick(); },
			this, 0, false);
#else
		while (isRunning_)
		{
			tick();
		}
#endif
	}

	void stop()
	{
		isRunning_ = false;

		OP_LOG_DEBUG("main loop stopped");
	}

private:
	std::unordered_map<entt::id_type, World> worlds_;
	// TODO: not sure if this order belongs here,
	// or if engine should be aware of what a source and target worlds are,
	// or how to run.
	std::vector<entt::id_type> worldOrder_;

	std::deque<AnyPlugin> plugins_;

	bool isRunning_ = true;
};

} // namespace engine