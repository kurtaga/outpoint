#pragma once

#include <filesystem>

#include "ecs/Entity.hpp"
#include "core/Copc.hpp"

#include "app/ecs/Components.hpp"

namespace app
{
    struct GltfImportEvent
    {
        std::filesystem::path path;
        ecs::Entity parent;
    };

    struct CopcLoadEvent
    {
        core::Copc* copc;
        std::filesystem::path path;
    };

    enum class StreamRequestType : uint8_t
    {
        Load,
        Evict
    };

    struct StreamRequestEvent
    {
        ecs::Entity entity;

        StreamResidency from;
        StreamResidency to;

        StreamRequestType type;
    };
    
    enum class StreamResultType : uint8_t
    {
        Success,
        Fail
    };

    struct StreamResultEvent
    {
        ecs::Entity entity;

        StreamResidency from;
        StreamResidency to;

        StreamResultType type;
        std::string message;
    };
}