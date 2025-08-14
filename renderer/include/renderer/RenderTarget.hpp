#pragma once

#include <cstdint>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
    class RenderTarget
    {
    public:
        struct TargetViews
        {
            wgpu::TextureView color;
            wgpu::TextureView depth;  // nullptr if not used
        };

        virtual ~RenderTarget() = default;

        virtual TargetViews acquire() = 0;
        virtual void present() const = 0;

        virtual uint32_t width() const = 0;
        virtual uint32_t height() const = 0;
    };
}