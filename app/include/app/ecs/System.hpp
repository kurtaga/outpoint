#pragma once

#include "ecs/Loop.hpp"
#include "ecs/System.hpp"

#include "app/ecs/Components.hpp"
#include "app/renderer/RenderSubmission.hpp"

// TODO: rename file to Context.hpp or similiar?

namespace app
{
    struct Context
    {
        renderer::RenderSubmission& submission;
        CameraUniform& camera;
        double dt = 0.0; // delta time
    };

    using System = ecs::System<Context>;

    using Loop = ecs::Loop<Context>;
}
