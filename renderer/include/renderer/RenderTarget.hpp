#pragma once

#include <cstdint>
#include <vector>
#include <optional>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

    struct RenderTargetViews
    {
        std::vector<wgpu::TextureView> colors;
		std::optional<wgpu::TextureView> depth; // nullopt if not used
    };

    class RenderTarget
    {
    public:
        virtual ~RenderTarget() = default;

        virtual RenderTargetViews acquire() = 0;
        virtual void present() const = 0;

        virtual uint32_t width() const = 0;
        virtual uint32_t height() const = 0;

        virtual std::vector<wgpu::TextureFormat> colorFormats() const = 0;
        virtual std::optional<wgpu::TextureFormat> depthFormat() const = 0;
    };
}