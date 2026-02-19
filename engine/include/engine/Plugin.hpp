#pragma once

#include <concepts>

namespace engine
{

// Forward declaration.
struct Engine;

// Plugin concept.
// A plugin is something that configures the engine, sometimes
// that is registering systems, sometimes just putting a context varible
// in the world (so other plugins can find it).
// It can optionally expose require() method, where it can assert
// its requirements, such as presence of another plugin.
template <typename T>
concept Plugin = requires(T plugin, Engine& engine)
{
	{ plugin.build(engine) } -> std::same_as<void>;
};

} // namespace engine