#pragma once

#include <cstdint>
#include <vector>
#include <optional>

#include "renderer/Texture.hpp"

namespace renderer
{

    class RenderTarget
    {
    public:
        virtual ~RenderTarget() = default;

        virtual std::vector<Texture> colorTextures() = 0;
        virtual std::optional<Texture>& depthTexture() = 0;

        virtual void present() const = 0;

        // Getters
        virtual std::vector<wgpu::TextureFormat> formats() const = 0;
        virtual uint32_t width() const = 0;
        virtual uint32_t height() const = 0;
    };
}