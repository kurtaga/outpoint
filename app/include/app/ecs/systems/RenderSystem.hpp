#pragma once

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"

namespace app
{
    class RenderSystem : public System
    {
    public:
        void run(ecs::Services& services, Context& context) override
        {
            auto& renderer = services.get<renderer::Renderer>();
            auto& renderGraph = services.get<renderer::RenderGraph>();
            auto& swapchainTarget = services.get<renderer::SwapchainTarget>();

            renderer.render(renderGraph, context.frameInput, swapchainTarget);
        }

        std::string name() override { return "Render system"; }
    };

}