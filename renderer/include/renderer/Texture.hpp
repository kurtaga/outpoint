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
            : handle_(handle), format_(format), width_(width), height_(height), usage_(usage), label_(std::move(label))
        {
        }

        explicit operator bool() const { return static_cast<bool>(handle_); }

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