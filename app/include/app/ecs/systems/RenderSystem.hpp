#pragma once

#include "renderer/Renderer.hpp"
#include "renderer/SwapchainTarget.hpp"

#include "app/renderer/Render.hpp"
#include "app/ecs/Components.hpp"

namespace app
{
    class RenderSystem
    {
    public:
        RenderSystem(renderer::Renderer& renderer)
            : renderer_(renderer)
        {
        }

        void update(renderer::RenderGraph& renderGraph,
            const renderer::FrameInput& frameInput,
            renderer::SwapchainTarget& swapchainTarget)
        {
            renderer_.render(renderGraph, frameInput, swapchainTarget);
        }

    private:
        renderer::Renderer& renderer_;
    };

}