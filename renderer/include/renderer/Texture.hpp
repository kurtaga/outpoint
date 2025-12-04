#pragma once

#include <cstdint>
#include <string>
#include <webgpu/webgpu_cpp.h>

namespace renderer
{
    class Texture
    {
    public:
        Texture() = default;

        Texture(wgpu::Texture handle, wgpu::TextureFormat format, uint32_t width, uint32_t height,
            wgpu::TextureUsage usage, std::string label = {})
            : handle_(handle), format_(format), width_(width), height_(height),
            usage_(usage), label_(std::move(label))
        {
        }

        // Copy constructor
        Texture(const Texture&) = delete;

        // Copy assignment
        Texture& operator=(const Texture&) = delete;

        // Move constructor
        Texture(Texture&& other) noexcept
            : handle_(other.handle_),
            format_(other.format_),
            width_(other.width_),
            height_(other.height_),
            usage_(other.usage_),
            label_(std::move(other.label_))
        {
            other.handle_ = nullptr; // so its destructor won’t destroy
        }

        // Move assignment
        Texture& operator=(Texture&& other) noexcept
        {
            if (this != &other)
            {
                destroy(); // destroy the one being overriden

                handle_ = other.handle_;
                format_ = other.format_;
                width_ = other.width_;
                height_ = other.height_;
                usage_ = other.usage_;
                label_ = std::move(other.label_);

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
                //handle_.Destroy(); // GPU resource release
                handle_ = nullptr;
            }
        }

        // TODO: understand what a view is
        // Create a view
        wgpu::TextureView view(const wgpu::TextureViewDescriptor* desc = nullptr) const
        {
            return handle_.CreateView(desc);
        }

        // Getters
        wgpu::Texture& handle() { return handle_; }
        const wgpu::Texture& handle() const { return handle_; }

        wgpu::TextureFormat format() const { return format_; }
        //wgpu::Extent3D size() const { return size_; }
        uint32_t width() const { return width_; }
        uint32_t height() const { return height_; }
        wgpu::TextureUsage usage() const { return usage_; }

        std::string& label() { return label_; }
        const std::string& label() const { return label_; }

    private:
        wgpu::Texture handle_{};
        wgpu::TextureFormat format_ = wgpu::TextureFormat::Undefined;
        uint32_t width_;
        uint32_t height_;
        wgpu::TextureUsage usage_ = wgpu::TextureUsage::None;
        std::string label_;
    };
}