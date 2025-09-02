#pragma once

#include <cstdint>
#include <vector>
#include <optional>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
    class RenderTarget
    {
    public:
        struct TargetViews
        {
            std::vector<wgpu::TextureView> colors;
            wgpu::TextureView depth;  // nullptr if not used
        };

        virtual ~RenderTarget() = default;

        virtual TargetViews acquire() = 0;
        virtual void present() const = 0;

        virtual uint32_t width() const = 0;
        virtual uint32_t height() const = 0;

        virtual std::vector<wgpu::TextureFormat> colorFormats() const = 0;
        virtual std::optional<wgpu::TextureFormat> depthFormat() const = 0;
    };
}