#pragma once

#include <array>
#include <vector>
#include <functional>
#include <unordered_set>
#include <typeindex>

#include <entt/entt.hpp>

#include "engine/World.hpp"
#include "engine/Scheduler.hpp"
#include "engine/Plugin.hpp"
#include "core/Log.hpp"

namespace engine
{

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

	template<Plugin P>
	Engine& addPlugin(P plugin)
	{
		plugins_.insert(std::type_index(typeid(P)));

		if constexpr (requires { plugin.require(*this); })
		{
			plugin.require(*this);
		}

		plugin.build(*this);

		return *this;
	}

	template<Plugin P>
	bool hasPlugin() const
	{
		return plugins_.contains(std::type_index(typeid(P)));
	}

	void requestShutdown()
	{
		isRunning_ = false;
	}

	// Accessors
	[[nodiscard]] bool shouldShutdown() { return !isRunning_; }

	// Getters
	[[nodiscard]] World& main() { return main_; }
	[[nodiscard]] World& render()	{ return render_; }
	[[nodiscard]] Scheduler& scheduler() { return scheduler_; }

private:
	World main_;
	World render_;

	Scheduler scheduler_;

	bool isRunning_ = true;

	// Set of already registered plugins.
	std::unordered_set<std::type_index> plugins_;
};

} // namespace engine
