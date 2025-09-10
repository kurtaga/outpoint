#pragma once

#include <memory>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "core/Point.hpp"
#include "rrc/Registry.hpp"
#include "renderer/Device.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/RenderTarget.hpp"
#include "renderer/Shader.hpp"
#include "renderer/RenderPassBuilder.hpp"
#include "renderer/ComputePassBuilder.hpp"
#include "renderer/Pipeline.hpp"
#include "renderer/RenderGraph.hpp"

namespace renderer
{
    class Renderer
    {
    public:

        Renderer(Device& device, Allocator& allocator);

        void init();

        void render(RenderTarget& renderTarget, rrc::Registry& registry);

    private:
        Device& device_;
        Allocator& allocator_;
        RenderGraph renderGraph_;    
    };
}