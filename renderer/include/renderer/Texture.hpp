#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

// Texture usage presets that map to common wgpu::TextureUsage combinations.
// TODO: think about the fact RenderTarget and DepthStencil
// also have sampled usage (if that is really ok).
enum class TextureUsage : uint8_t
{
	None,
	Sampled, // sampled in shaders
	Storage, // compute read/write
	// Both RenderTarget and DepthStencil include TextureBinding by default because
	// render targets are almost always sampled later (post-processing, deferred
	// rendering, shadow sampling, SSAO, etc.).
	RenderTarget, // color attachment and sampled 
	DepthStencil, // depth attachment and sampled 
};

constexpr wgpu::TextureUsage to_wgpu(TextureUsage usage)
{
	switch (usage)
	{
	case TextureUsage::None:
		return wgpu::TextureUsage::None;
	case TextureUsage::Sampled:
		return wgpu::TextureUsage::TextureBinding | wgpu::TextureUsage::CopyDst;
	case TextureUsage::Storage:
		return wgpu::TextureUsage::StorageBinding | wgpu::TextureUsage::CopyDst;
	case TextureUsage::RenderTarget:
		return wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
	case TextureUsage::DepthStencil:
		return wgpu::TextureUsage::RenderAttachment | wgpu::TextureUsage::TextureBinding;
	default:
		return wgpu::TextureUsage::None;
	}
}

constexpr const char* to_string(TextureUsage usage)
{
	switch (usage)
	{
	case TextureUsage::Sampled:
		return "Sampled";
	case TextureUsage::Storage:
		return "Storage";
	case TextureUsage::RenderTarget:
		return "RenderTarget";
	case TextureUsage::DepthStencil:
		return "DepthStencil";
	default:
		return "Unknown";
	}
}

struct TextureDesc
{
	uint32_t width = 1;
	uint32_t height = 1;
	// For 2D textures this acts as array layers:
	// - 1: normal 2D texture,
	// - n: 2D texture array with n layers,
	// - 6: one cubemap (6 faces),
	// - 6*n: cubemap array (n cubemaps)
	// For 3D textures this is the depth.
	uint32_t depthOrArrayLayers = 1;

	wgpu::TextureDimension dimension = wgpu::TextureDimension::e2D;
	wgpu::TextureFormat format = wgpu::TextureFormat::RGBA8Unorm;
	TextureUsage usage = TextureUsage::Sampled;

	// Number of mipmap levels to allocate for this texture.
	// This only reserves storage for the mip chain and does not
	// automatically generate lower-resolution mip levels.
	// You must explicitly upload or generate mip data yourself.
	// That is why in Device::writeTexture we have mipLevel parameter.
	uint32_t mipLevelCount = 1;

	// MSAA sample count per pixel.
	// MSAA textures can not have mipmaps (mipLevelCount must be 1).
	uint32_t sampleCount = 1; // >1 for MSAA

	std::string_view label = {};
};

// Thin wrapper around wgpu::Texture.
// Created by Device::createTexture(), not directly.
class Texture
{
public:
	Texture() = default;
	Texture(wgpu::Texture handle, const TextureDesc& desc);
	~Texture();

	// Non-copyable.
	Texture(const Texture& other) = delete;
	Texture& operator=(const Texture& other) = delete;

	// Moveable.
	Texture(Texture&& other) noexcept;
	Texture& operator=(Texture&& other) noexcept;

	explicit operator bool() const { return static_cast<bool>(texture_); }

	// Create a view for binding to shaders or as attachment.
	[[nodiscard]] wgpu::TextureView createView() const;
	[[nodiscard]] wgpu::TextureView createView(const wgpu::TextureViewDescriptor& desc) const;

	// Getters
	[[nodiscard]] wgpu::Texture& handle() { return texture_; }
	[[nodiscard]] const wgpu::Texture& handle() const { return texture_; }
	[[nodiscard]] uint32_t width() const { return width_; }
	[[nodiscard]] uint32_t height() const { return height_; }
	[[nodiscard]] uint32_t depthOrArrayLayers() const { return depthOrArrayLayers_; }
	[[nodiscard]] wgpu::TextureFormat format() const { return format_; }
	[[nodiscard]] TextureUsage usage() const { return usage_; }
	[[nodiscard]] uint32_t mipLevelCount() const { return mipLevelCount_; }
	[[nodiscard]] uint32_t sampleCount() const { return sampleCount_; }
	[[nodiscard]] const std::string& label() const { return label_; }

	// Bytes per pixel for common uncompressed formats.
	// Returns 0 for unsupported/compressed formats.
	[[nodiscard]] uint32_t bytesPerPixel() const;

private:
	wgpu::Texture texture_;

	uint32_t width_ = 0;
	uint32_t height_ = 0;
	uint32_t depthOrArrayLayers_ = 0;

	wgpu::TextureFormat format_ = wgpu::TextureFormat::RGBA8Unorm;
	TextureUsage usage_ = TextureUsage::Sampled;

	uint32_t mipLevelCount_ = 1;
	uint32_t sampleCount_ = 1;

	std::string label_;
};

} // namespace renderer
