#include "engine/World.hpp"

namespace engine::world
{

void default_runner(World& world)
{
    if (!world.hasStarted)
    {
        for (auto scheduleId : world.startupOrder)
        {
            run_sequential(world.schedules.at(scheduleId), world.registry);
        }

        world.hasStarted = true;
    }

    for (auto scheduleId : world.order)
    {
        run_sequential(world.schedules.at(scheduleId), world.registry);
    }
}

} // namespace engine::world