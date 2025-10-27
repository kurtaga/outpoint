#include "renderer/Renderer.hpp"

#include <webgpu/webgpu_cpp.h>

#include "rrc/Registry.hpp"
#include "core/Utils.hpp"
#include "renderer/Device.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/RenderTarget.hpp"
#include "renderer/RenderPipeline.hpp"
#include "renderer/Texture.hpp"
#include "renderer/RenderGraph.hpp"
#include "renderer/RenderPass.hpp"

namespace renderer
{
    Renderer::Renderer(Device& device, Allocator& allocator)
        : device_(device), allocator_(allocator)
    {
        std::monostate;
	}

    void Renderer::render(RenderGraph& graph, FrameInput& frameInput, RenderTarget& renderTarget)
    {
        graph.execute(frameInput, renderTarget, device_, allocator_);
    }
}