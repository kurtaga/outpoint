#pragma once

#include <vector>
#include <numeric>
#include <utility>
#include <memory>
#include <chrono>

#include "ecs/System.hpp"

namespace ecs
{
    struct SystemSnapshot
    {
        std::string name;
        double lastDuration = 0.0; // milliseconds
        double averageDuration = 0.0; // milliseconds
    };

    struct LoopSnapshot
    {
        std::vector<SystemSnapshot> systems;
        double totalDuration = 0.0; // milliseconds
    };

    template<typename StateT>
    class Loop
    {
    public:
        template<SystemType<StateT> S, typename... Args>
        S& addSystem(Args&&... args)
        {
            auto ptr = std::make_unique<S>(std::forward<Args>(args)...);
            S& ref = *ptr;

            systems_.push_back(std::move(ptr));

            systemSnaps_.push_back(SystemSnapshot{ ref.name(), 0.0, 0.0 });

            return ref;
        }

        void run(StateT& state)
        {
            using clock = std::chrono::high_resolution_clock;

            const size_t n = systems_.size();
            for (size_t i = 0; i < n; i++)
            {
                std::unique_ptr<System<StateT>>& system = systems_[i];

                auto start = clock::now();
                system->run(state);
                auto end = clock::now();

                double duration = std::chrono::duration<double, std::milli>(end - start).count();

                SystemSnapshot& snap = systemSnaps_[i];
                snap.lastDuration = duration;
            }
        }

        LoopSnapshot snapshot()
        {
            double totalDuration = std::accumulate(
                systemSnaps_.begin(), systemSnaps_.end(), 0.0,
                [](double sum, const SystemSnapshot& s)
                {
                    return sum + s.lastDuration;
                });
            return LoopSnapshot{ systemSnaps_, totalDuration };
        }

    private:
        std::vector<std::unique_ptr<System<StateT>>> systems_;

        std::vector<SystemSnapshot> systemSnaps_;
    };
}