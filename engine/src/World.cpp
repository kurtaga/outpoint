#include "engine/World.hpp"

namespace engine::world
{

void default_update(World& world)
{
    if (!world.hasStarted)
    {
        for (auto scheduleId : world.startupOrder)
        {
            schedule::run_sequential(world.schedules.at(scheduleId),
                world.registry);
        }

        world.hasStarted = true;
    }

    for (auto scheduleId : world.frameOrder)
    {
        schedule::run_sequential(world.schedules.at(scheduleId),
            world.registry);
    }
}

} // namespace engine::world