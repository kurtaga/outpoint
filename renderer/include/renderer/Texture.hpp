#pragma once

#include <cstdint>
#include <string>
#include <webgpu/webgpu_cpp.h>

namespace renderer
{
    enum class TextureUsage
    {
        None,
        Swapchain,
        RenderTarget,
        DepthTarget,
        Binding,
        Storage,
    };

    constexpr wgpu::TextureUsage to_wgpu(TextureUsage usage)
    {
        switch (usage)
        {
        case TextureUsage::None:
            return wgpu::TextureUsage::None;

        case TextureUsage::Swapchain:
            return wgpu::TextureUsage::RenderAttachment;

        case TextureUsage::RenderTarget:
            return wgpu::TextureUsage::RenderAttachment |
                wgpu::TextureUsage::TextureBinding |
                wgpu::TextureUsage::CopyDst;

        case TextureUsage::DepthTarget:
            return wgpu::TextureUsage::RenderAttachment |
                wgpu::TextureUsage::TextureBinding;

        case TextureUsage::Binding:
            return wgpu::TextureUsage::TextureBinding |
                wgpu::TextureUsage::CopyDst;

        case TextureUsage::Storage:
            return wgpu::TextureUsage::StorageBinding |
                wgpu::TextureUsage::CopyDst;
        }
    }

    static uint32_t bytes_per_pixel(wgpu::TextureFormat format)
    {
        switch (format)
        {
        case wgpu::TextureFormat::RGBA8Unorm:
        case wgpu::TextureFormat::RGBA8UnormSrgb:
            return 4;

        case wgpu::TextureFormat::R8Unorm:
            return 1;

        case wgpu::TextureFormat::RG8Unorm:
            return 2;

        case wgpu::TextureFormat::R32Float:
            return 4;

        case wgpu::TextureFormat::RGBA32Float:
            return 16;

        default:
            throw std::runtime_error("Unsupported texture format for WriteTexture");
        }
    }

    struct TextureDesc
    {
        uint32_t width = 1;
        uint32_t height = 1;
        uint32_t depth = 1; // depth or layers
        wgpu::TextureDimension dimension = wgpu::TextureDimension::e2D;
        wgpu::TextureFormat format;
        TextureUsage usage;
        //uint32_t mipLevels = 1;
        //uint32_t sampleCount = 1;
        std::string label;
    };

    // TODO: differentiate between 2D and 3D textures
    class Texture
    {
    public:
        Texture() = default;

        Texture(wgpu::Texture handle, TextureDesc desc)
            : handle_(handle), desc_(std::move(desc))
        {
        }

        // Copy constructor
        Texture(const Texture&) = delete;

        // Copy assignment
        Texture& operator=(const Texture&) = delete;

        // Move constructor
        Texture(Texture&& other) noexcept
            : handle_(other.handle_), desc_(other.desc_)
        {
            other.handle_ = nullptr; // so its destructor won’t destroy
        }

        // Move assignment
        Texture& operator=(Texture&& other) noexcept
        {
            if (this != &other)
            {
                //destroy(); // destroy the one being overriden

                handle_ = other.handle_;
                desc_ = other.desc_;

                other.handle_ = nullptr;
            }

            return *this;
        }

        ~Texture()
        {
            //destroy(); // TODO: do i need to destroy destroy Dawn objects?
        }

        explicit operator bool() const { return static_cast<bool>(handle_); }

        void destroy()
        {
            if (handle_)
            {
                //handle_.Destroy(); // Gpu release
                handle_ = nullptr;
            }
        }

        // TODO: understand what a view is better
        // Create a view
        wgpu::TextureView view(const wgpu::TextureViewDescriptor* desc = nullptr) const
        {
            return handle_.CreateView(desc);
        }

        // Getters
        wgpu::Texture& handle() { return handle_; }
        const wgpu::Texture& handle() const { return handle_; }
        uint32_t width()  const { return desc_.width; }
        uint32_t height() const { return desc_.height; }
        uint32_t depth() const { return desc_.depth; }
        wgpu::TextureFormat format() const { return desc_.format; }
        TextureUsage usage() const { return desc_.usage; }
        wgpu::TextureDimension dimension() const { return desc_.dimension; }
        const std::string& label() const { return desc_.label; }

    private:
        wgpu::Texture handle_{};

        TextureDesc desc_;
    };
}