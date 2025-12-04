#pragma once

#include <utility>

#include <entt/entt.hpp>

namespace ecs
{
    class Dispatcher
    {
    public:

        Dispatcher() = default;

        Dispatcher(const Dispatcher&) = delete;

        Dispatcher& operator=(const Dispatcher&) = delete;

        Dispatcher(Dispatcher&&) = delete;

        Dispatcher& operator=(Dispatcher&&) = delete;

        template<typename Event, typename... Args>
        void trigger(Args&&... args)
        {
            Event event{ std::forward<Args>(args)... };
            dispatcher_.trigger(event);
        }

        template<typename Event>
        void trigger(const Event& event)
        {
            dispatcher_.trigger(event);
        }

        template<typename Event, typename... Args>
        void enqueue(Args&&... args)
        {
            dispatcher_.enqueue<Event>(std::forward<Args>(args)...);
        }

        template<typename Event>
        void dispatch()
        {
            dispatcher_.update<Event>();
        }

        // Dispatch all events
        void dispatch()
        {
            dispatcher_.update();
        }

        template<typename Event, auto Fn, typename Instance>
        void subscribe(Instance& instance)
        {
            dispatcher_.sink<Event>().connect<Fn>(instance);
        }

        template<typename Event, auto Fn, typename Instance>
        void unsubscribe(Instance& instance)
        {
            dispatcher_.sink<Event>().disconnect<Fn>(instance);
        }

        template<typename Event, typename Instance>
        void unsubscribeAll(Instance& instance)
        {
            dispatcher_.sink<Event>().disconnect(&instance);
        }

        void clear()
        {
            // clears all queues and listeners
            dispatcher_ = entt::dispatcher{};
        }

    private:
        entt::dispatcher dispatcher_;
    };
}