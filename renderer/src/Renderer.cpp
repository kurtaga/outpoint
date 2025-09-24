#include "renderer/Renderer.hpp"

#include <webgpu/webgpu_cpp.h>

#include "rrc/Registry.hpp"
#include "core/Utils.hpp"
#include "renderer/Device.hpp"
#include "renderer/FrameInput.hpp"
#include "renderer/RenderTarget.hpp"

#include "renderer/RenderPipeline.hpp"
#include "renderer/Texture.hpp"
#include "renderer/Allocator.hpp"

namespace renderer
{
 
    Renderer::Renderer(Device& device, Allocator& allocator)
        : device_(device), allocator_(allocator)
    {

	}

    void Renderer::render(rrc::Registry& rrc, FrameInput& frameInput, RenderTarget& renderTarget)
    {
        // TODO: implement
    }
}