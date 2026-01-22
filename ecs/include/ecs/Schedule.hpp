#pragma once

#include <array>
#include <cstddef>
#include <vector>
#include <memory>
#include <string>
#include <chrono>
#include <type_traits>
#include <cassert>

#include "ecs/Stage.hpp"
#include "ecs/System.hpp"

namespace ecs
{

// Forward declarations
class World;
class Events;

#define ECS_ENABLE_METRICS 1
#if ECS_ENABLE_METRICS

// Per-system timing information.
struct SystemTiming
{
    std::string name;
    double durationMs = 0.0; // last frame duration
    double averageDurationMs = 0.0;
    uint64_t runCount = 0;
};

// Timing for a stage.
struct StageTiming
{
    Stage stage = Stage::Input;
    std::vector<SystemTiming> systems;
    double durationMs = 0.0; // sum of system timings
};

// Timing for the full schedule.
struct ScheduleTiming
{
    std::vector<StageTiming> stages;
    double durationMs = 0.0;
};

// Higher-level schedule metrics.
struct ScheduleMetrics
{
    ScheduleTiming timing;
    std::size_t systemCount = 0; // total number of systems
};

#endif

// TODO: use entt::organizer that builds DAG, then you can execute
// in parallel inside stages.

// Schedule manages system execution order.
// Systems are grouped into stages, and stages run in order.
class Schedule
{
public:
    // Add a system to run in the specified stage.
    // Systems within a stage run in the order they were added.
    // Returns a reference to the created system.
    template<SystemType S, typename... Args>
    S& addSystem(Stage stage, Args&&... args)
    {
        auto system = std::make_unique<S>(std::forward<Args>(args)...);
        S& ref = *system;

        SystemEntry entry;
        entry.system = std::move(system);
        entry.timing.name = ref.name();

        stages_[to_index(stage)].push_back(std::move(entry));

        return ref;
    }

    // Initialize all systems.
    // Called once after all systems are added.
    void init(World& world, Events& events)
    {
        assert(!initialized_ && "Schedule::init called more than once");

        if (initialized_)
        {
            return; // already initialized
        }

        SystemContext context{ world, events };

        for (auto& stage : stages_)
        {
            for (auto& entry : stage)
            {
                entry.system->init(context);
            }
        }

        initialized_ = true;
    }

    // Run all systems in stage order. Call every frame.
    void run(World& world, Events& events)
    {
        assert(initialized_ && "Schedule::run called before Schedule::init");

        // TODO: steady_clock vs high_resolution_clock
        using Clock = std::chrono::steady_clock;

        SystemContext context{ world, events };

        for (auto& stage : stages_)
        {
            for (auto& entry : stage)
            {
#if ECS_ENABLE_METRICS
                // TODO: runtime toggle metrics option as well as current compile-time.

                // Could have used core::time_it here, but we want to
                // keep ecs independent of other modules.
                auto start = Clock::now();
                entry.system->run(context);
                auto end = Clock::now();

                double durationMs = std::chrono::duration<double, std::milli>(end - start).count();

                entry.timing.durationMs = durationMs;
                entry.timing.runCount++;

                double n = static_cast<double>(entry.timing.runCount);
                entry.timing.averageDurationMs += (durationMs - entry.timing.averageDurationMs) / n;
#else
                entry.system->run(context);
#endif
            }
        }
    }

    // Systems are shut down in reverse order, in case later systems
    // depend on earlier ones.
    void shutdown(World& world, Events& events)
    {
        assert(initialized_ && "Schedule::shutdown called before Schedule::init");

        SystemContext context{ world, events };

        for (int i = static_cast<int>(StageCount) - 1; i >= 0; i--)
        {
            auto& stage = stages_[i];

            for (auto it = stage.rbegin(); it != stage.rend(); it++)
            {
                it->system->shutdown(context);
            }
        }

        initialized_ = false;
    }

#if ECS_ENABLE_METRICS
    [[nodiscard]] ScheduleMetrics metrics() const
    {
        ScheduleMetrics metrics;
        metrics.systemCount = systemCount();

        // TODO: allocating every time metrics() is called (possibly every frame) is slow.
        metrics.timing.stages.reserve(StageCount);
        for (std::size_t i = 0; i < stages_.size(); i++)
        {
            StageTiming stage;
            stage.stage = static_cast<Stage>(i);
            stage.systems.reserve(stages_[i].size());

            for (const auto& entry : stages_[i])
            {
                stage.systems.push_back(entry.timing);
                stage.durationMs += entry.timing.durationMs;
            }

            metrics.timing.durationMs += stage.durationMs;
            metrics.timing.stages.push_back(std::move(stage));
        }

        return metrics;
    }
#endif

    [[nodiscard]] size_t systemCount(Stage stage) const noexcept
    {
        return stages_[to_index(stage)].size();
    }

    [[nodiscard]] size_t systemCount() const noexcept
    {
        size_t count = 0;
        for (const auto& stage : stages_)
        {
            count += stage.size();
        }

        return count;
    }

private:
    struct SystemEntry
    {
        std::unique_ptr<System> system;
#if ECS_ENABLE_METRICS
        SystemTiming timing;
#endif
    };

    std::array<std::vector<SystemEntry>, StageCount> stages_;

    bool initialized_ = false;
};

} // namespace ecs
