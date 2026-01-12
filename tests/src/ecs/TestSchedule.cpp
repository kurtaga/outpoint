#include <gtest/gtest.h>

#include "ecs/Schedule.hpp"
#include "ecs/World.hpp"
#include "ecs/Events.hpp"

namespace tests
{

using namespace ecs;

// Systems

// Tracks lifecycle calls for verification
struct LifecycleTracker
{
    bool initCalled = false;
    int runCount = 0;
    bool shutdownCalled = false;
    int order = 0;

    static int sOrderCounter;
};

int LifecycleTracker::sOrderCounter = 0;

class TrackedSystem : public System
{
public:
    explicit TrackedSystem(LifecycleTracker& tracker)
        : tracker_(tracker)
    {
    }

    void init(SystemContext& ctx) override
    {
        tracker_.initCalled = true;
        tracker_.order = LifecycleTracker::sOrderCounter++;
    }

    void run(SystemContext& ctx) override
    {
        tracker_.runCount++;
    }

    void shutdown(SystemContext& ctx) override
    {
        tracker_.shutdownCalled = true;
    }

    std::string_view name() const noexcept override
    {
        return "TrackedSystem";
    }

private:
    LifecycleTracker& tracker_;
};

// Simple counter system
class CounterSystem : public System
{
public:
    void run(SystemContext& ctx) override
    {
        counter++;
    }

    std::string_view name() const noexcept override
    {
        return "CounterSystem";
    }

    int counter = 0;
};

// System that modifies world
class SpawnerSystem : public System
{
public:
    void run(SystemContext& ctx) override
    {
        if (spawnCount > 0)
        {
            ctx.world.create();
            spawnCount--;
            spawned++;
        }
    }

    std::string_view name() const noexcept override
    {
        return "SpawnerSystem";
    }

    int spawnCount = 0;
    int spawned = 0;
};

// Schedule Construction

TEST(ScheduleTest, DefaultConstructedHasNoSystems)
{
    Schedule schedule;

    EXPECT_EQ(schedule.systemCount(), 0u);
}

// Adding Systems

TEST(ScheduleTest, AddSystemIncrementsCount)
{
    Schedule schedule;

    schedule.addSystem<CounterSystem>(Stage::Update);

    EXPECT_EQ(schedule.systemCount(), 1u);
    EXPECT_EQ(schedule.systemCount(Stage::Update), 1u);
    EXPECT_EQ(schedule.systemCount(Stage::Input), 0u);
}

TEST(ScheduleTest, AddSystemReturnsReference)
{
    Schedule schedule;

    CounterSystem& sys = schedule.addSystem<CounterSystem>(Stage::Update);
    sys.counter = 42;

    EXPECT_EQ(sys.counter, 42);
}

TEST(ScheduleTest, AddMultipleSystemsToSameStage)
{
    Schedule schedule;

    schedule.addSystem<CounterSystem>(Stage::Update);
    schedule.addSystem<CounterSystem>(Stage::Update);
    schedule.addSystem<CounterSystem>(Stage::Update);

    EXPECT_EQ(schedule.systemCount(Stage::Update), 3u);
}

TEST(ScheduleTest, AddSystemsToDifferentStages)
{
    Schedule schedule;

    schedule.addSystem<CounterSystem>(Stage::Input);
    schedule.addSystem<CounterSystem>(Stage::Update);
    schedule.addSystem<CounterSystem>(Stage::Render);

    EXPECT_EQ(schedule.systemCount(), 3u);
    EXPECT_EQ(schedule.systemCount(Stage::Input), 1u);
    EXPECT_EQ(schedule.systemCount(Stage::Update), 1u);
    EXPECT_EQ(schedule.systemCount(Stage::Render), 1u);
}

// Lifecycle

TEST(ScheduleTest, InitCallsSystemInit)
{
    Schedule schedule;
    World world;
    Events events;

    LifecycleTracker tracker;
    schedule.addSystem<TrackedSystem>(Stage::Update, tracker);

    EXPECT_FALSE(tracker.initCalled);

    schedule.init(world, events);

    EXPECT_TRUE(tracker.initCalled);
}

TEST(ScheduleTest, RunCallsSystemRun)
{
    Schedule schedule;
    World world;
    Events events;

    LifecycleTracker tracker;
    schedule.addSystem<TrackedSystem>(Stage::Update, tracker);
    schedule.init(world, events);

    EXPECT_EQ(tracker.runCount, 0);

    schedule.run(world, events);
    schedule.run(world, events);
    schedule.run(world, events);

    EXPECT_EQ(tracker.runCount, 3);
}

TEST(ScheduleTest, ShutdownCallsSystemShutdown)
{
    Schedule schedule;
    World world;
    Events events;

    LifecycleTracker tracker;
    schedule.addSystem<TrackedSystem>(Stage::Update, tracker);
    schedule.init(world, events);

    EXPECT_FALSE(tracker.shutdownCalled);

    schedule.shutdown(world, events);

    EXPECT_TRUE(tracker.shutdownCalled);
}

// Execution Order

TEST(ScheduleTest, SystemsRunInStageOrder)
{
    Schedule schedule;
    World world;
    Events events;

    LifecycleTracker::sOrderCounter = 0;

    LifecycleTracker inputTracker;
    LifecycleTracker updateTracker;
    LifecycleTracker renderTracker;

    schedule.addSystem<TrackedSystem>(Stage::Render, renderTracker);
    schedule.addSystem<TrackedSystem>(Stage::Input, inputTracker);
    schedule.addSystem<TrackedSystem>(Stage::Update, updateTracker);

    schedule.init(world, events);

    // Init order should be: Input(0), Update(1), Render(2)
    EXPECT_LT(inputTracker.order, updateTracker.order);
    EXPECT_LT(updateTracker.order, renderTracker.order);
}

TEST(ScheduleTest, SystemsWithinStageRunInAddOrder)
{
    Schedule schedule;
    World world;
    Events events;

    LifecycleTracker::sOrderCounter = 0;

    LifecycleTracker first;
    LifecycleTracker second;
    LifecycleTracker third;

    schedule.addSystem<TrackedSystem>(Stage::Update, first);
    schedule.addSystem<TrackedSystem>(Stage::Update, second);
    schedule.addSystem<TrackedSystem>(Stage::Update, third);

    schedule.init(world, events);

    EXPECT_EQ(first.order, 0);
    EXPECT_EQ(second.order, 1);
    EXPECT_EQ(third.order, 2);
}

// System-World Interaction

TEST(ScheduleTest, SystemCanAccessWorld)
{
    Schedule schedule;
    World world;
    Events events;

    SpawnerSystem& spawner = schedule.addSystem<SpawnerSystem>(Stage::Update);
    spawner.spawnCount = 3;

    schedule.init(world, events);

    // Root + its children from spawning
    size_t initialCount = 1; // root

    schedule.run(world, events);
    schedule.run(world, events);
    schedule.run(world, events);

    EXPECT_EQ(spawner.spawned, 3);
}

// Metrics (if enabled)

#if ECS_ENABLE_METRICS

TEST(ScheduleTest, MetricsReturnsSystemCount)
{
    Schedule schedule;
    World world;
    Events events;

    schedule.addSystem<CounterSystem>(Stage::Update);
    schedule.addSystem<CounterSystem>(Stage::Update);
    schedule.init(world, events);

    auto metrics = schedule.metrics();

    EXPECT_EQ(metrics.systemCount, 2u);
}

TEST(ScheduleTest, MetricsTracksDuration)
{
    Schedule schedule;
    World world;
    Events events;

    schedule.addSystem<CounterSystem>(Stage::Update);
    schedule.init(world, events);

    schedule.run(world, events);

    auto metrics = schedule.metrics();

    // Duration should be >= 0 (we ran something)
    EXPECT_GE(metrics.timing.durationMs, 0.0);
}

TEST(ScheduleTest, MetricsTracksRunCount)
{
    Schedule schedule;
    World world;
    Events events;

    schedule.addSystem<CounterSystem>(Stage::Update);
    schedule.init(world, events);

    schedule.run(world, events);
    schedule.run(world, events);
    schedule.run(world, events);

    auto metrics = schedule.metrics();

    ASSERT_FALSE(metrics.timing.stages.empty());
    ASSERT_FALSE(metrics.timing.stages[static_cast<size_t>(Stage::Update)].systems.empty());

    const auto& systemTiming = metrics.timing.stages[static_cast<size_t>(Stage::Update)].systems[0];
    EXPECT_EQ(systemTiming.runCount, 3u);
}

#endif // ECS_ENABLE_METRICS

} // namespace tests
