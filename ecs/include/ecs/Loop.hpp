#pragma once

#include <vector>
#include <string>
#include <numeric>
#include <utility>
#include <memory>
#include <chrono>

#include "ecs/System.hpp"
#include "ecs/Dispatcher.hpp"
#include "ecs/Services.hpp"

namespace ecs
{
    struct SystemSnapshot
    {
        std::string name;
        double lastDuration = 0.0; // ms
        double averageDuration = 0.0; // ms
    };

    struct LoopSnapshot
    {
        std::vector<SystemSnapshot> systems;
        double totalDuration = 0.0; // ms
    };

    template<typename ContextT>
    class Loop
    {
    public:
        template<typename ServiceT>
        void addService(ServiceT& instance)
        {
            services_.bind(instance);
        }

        template<SystemType<ContextT> SystemT, typename... Args>
        SystemT& addSystem(Args&&... args)
        {
            auto systemPtr = std::make_unique<SystemT>(std::forward<Args>(args)...);
            SystemT& system = *systemPtr;

            system.init(services_);

            systems_.push_back(std::move(systemPtr));

            systemSnaps_.push_back(SystemSnapshot{ system.name(), 0.0, 0.0 });

            return system;
        }

        void run(ContextT& context)
        {
            using clock = std::chrono::high_resolution_clock;

            const size_t n = systems_.size();
            for (size_t i = 0; i < n; i++)
            {
                std::unique_ptr<System<ContextT>>& system = systems_[i];

                auto start = clock::now();
                system->run(services_, context);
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
        std::vector<std::unique_ptr<System<ContextT>>> systems_;

        std::vector<SystemSnapshot> systemSnaps_;
        
        Services services_;
    };
}