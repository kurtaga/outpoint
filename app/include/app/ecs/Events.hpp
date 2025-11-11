#pragma once

#include <filesystem>

#include "ecs/Entity.hpp"
#include "core/Copc.hpp"

#include "app/ecs/Components.hpp"

namespace app
{
    struct CopcLoadEvent
    {
        core::Copc* copc;
        std::filesystem::path path;
    };

    struct StreamRequestEvent
    {
        ecs::Entity entity;
        StreamResidency target;
    };

    struct StreamCompletedEvent
    {
        ecs::Entity entity;
        StreamResidency target;
    };

    struct StreamFailedEvent
    {
        ecs::Entity entity;
        StreamResidency target;
    };
}