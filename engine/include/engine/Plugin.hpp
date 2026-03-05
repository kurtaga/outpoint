#pragma once

#include <concepts>

namespace engine
{

// Forward declaration.
class Engine;

// Plugin concept.
// A plugin configures the engine by registering systems, emplacing
// context variables, setting up hooks, etc.
// Required member function:
// - build(Engine&) - called immediately by Engine::addPlugin.
// Optional member functions:
// - require(Engine&) - called immediately by Engine::addPlugin,
//   before build;
// - finish(Engine&) - called after all plugins have been built,
//   by first Engine::run.
// Plugins are consumed by Engine::addPlugin and discarded. They should
// not hold any persistent state.
template <typename T>
concept Plugin = requires(T plugin, Engine& engine)
{
	{ plugin.build(engine) } -> std::same_as<void>;
};

} // namespace engine