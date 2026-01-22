#pragma once

#include <concepts>
#include <string_view>

namespace ecs
{

class World;
class Events;

// Per-frame execution context passed to systems.
// Bundles shared ECS services to keep system APIs stable as new inputs are added.
struct SystemContext
{
    World& world;
    Events& events;
};

// Base class for systems executed by a Schedule.
// Systems typically operate on entities/components and may also interact with
// global services (events, resources, etc.).
// Lifecycle:
// - init(): optional, called once after the system is added to a schedule,
// - run():  required, called every frame,
// - shutdown(): optional, called before the system is destroyed.
class System
{
public:
    virtual ~System() = default;

    // Optional initialization step.
    // Use for event subscriptions, caching queries, or allocating persistent state.
    virtual void init(SystemContext& context)
    {
    }

    // Per-frame update.
    virtual void run(SystemContext& context) = 0;

    // Optional teardown step.
    // Use to unsubscribe from events or release resources that require the World/Events to still exist.
    virtual void shutdown(SystemContext& context)
    {
    }

    // Debug/system name used for profiling and logging.
    virtual std::string_view name() const noexcept
    {
        return "Unnamed System";
    }
};

template<typename T>
concept SystemType = std::derived_from<T, System>;

} // namespace ecs
