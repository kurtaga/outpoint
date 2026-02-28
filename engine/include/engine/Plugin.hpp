#pragma once

#include <concepts>

namespace engine
{

// Forward declaration.
class Engine;

// Plugin concept.
// A plugin is something that configures the engine, sometimes
// that is registering systems, sometimes just putting a context varible
// in the world (so other plugins can find it).
// It can optionally expose
// - require() method, where it can assert its requirements,
// such as presence of another plugin.
// - finish() method, which executes after all plugins'
// build() function has run
// The plugin struct is meant to be temporary, consumed during
// engine::addPlugin() and then discarded, so it should not contain any state.
template <typename T>
concept Plugin = requires(T plugin, Engine& engine)
{
	{ plugin.build(engine) } -> std::same_as<void>;
};

} // namespace engine