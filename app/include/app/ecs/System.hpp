#pragma once

#include "ecs/Loop.hpp"
#include "ecs/System.hpp"

#include "app/renderer/FrameInput.hpp"
#include "app/ecs/Components.hpp"

// TODO: rename file to Context.hpp or similiar?

namespace app
{
    struct Context
    {
        renderer::FrameInput& frameInput;
        CameraUniform& camera;
        double dt = 0.0;
    };

    using System = ecs::System<Context>;

    using Loop = ecs::Loop<Context>;
}
