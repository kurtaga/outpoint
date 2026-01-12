#pragma once

#include <entt/entt.hpp>

namespace ecs
{

// Event bus for decoupled communication between systems.
// Wraps entt::dispatcher.
class Events
{
public:
    // Send an event immediately, constructing in-place
    template<typename EventT, typename... Args>
    void send(Args&&... args)
    {
        EventT event{ std::forward<Args>(args)... };

        dispatcher_.trigger(event);
    }

    // Queue an event, constructing in-place
    template<typename EventT, typename... Args>
    void enqueue(Args&&... args)
    {
        dispatcher_.enqueue<EventT>(std::forward<Args>(args)...);
    }

    // Subscribe a member function to an event type.
    // Usage: events.subscribe<MyEvent, &MyClass::onEvent>(this);
    template<typename EventT, auto MemberFn, typename T>
    void subscribe(T* instance)
    {
        dispatcher_.sink<EventT>().template connect<MemberFn>(*instance);
    }

    // Subscribe a free function to an event type
    template<typename EventT, auto FreeFn>
    void subscribe()
    {
        dispatcher_.sink<EventT>().template connect<FreeFn>();
    }

    // Unsubscribe a member function from an event type
    template<typename EventT, auto MemberFn, typename T>
    void unsubscribe(T* instance)
    {
        dispatcher_.sink<EventT>().template disconnect<MemberFn>(*instance);
    }

    // Unsubscribe all handlers for an instance from a specific event type
    template<typename EventT, typename T>
    void unsubscribeAll(T* instance)
    {
        dispatcher_.sink<EventT>().disconnect(instance);
    }

    // Dispatch queued events of one type
    template<typename EventT>
    void flush()
    {
        dispatcher_.update<EventT>();
    }

    // Dispatch queued events of all types
    void flushAll()
    {
        dispatcher_.update();
    }

    // Getters
    // Direct dispatcher access for advanced usage
    [[nodiscard]] entt::dispatcher& dispatcher() noexcept { return dispatcher_; }
    [[nodiscard]] const entt::dispatcher& dispatcher() const noexcept { return dispatcher_; }

private:
    entt::dispatcher dispatcher_;
};

} // namespace ecs
