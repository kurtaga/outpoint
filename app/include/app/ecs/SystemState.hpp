#pragma once

#include "ecs/World.hpp"
#include "rrc/Registry.hpp"
#include "core/InputState.hpp"
#include "renderer/Renderer.hpp"

#include "app/ecs/Components.hpp"

namespace app
{
    struct SystemState
    {
        ecs::World& world;
        rrc::Registry& rrc;
        renderer::Renderer& renderer;
        core::InputState& input;
        CameraState& camera;
        double dt = 0.0;
    };
}
