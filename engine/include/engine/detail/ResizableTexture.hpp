#pragma once

#include <string>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Texture.hpp"

namespace renderer
{
class Device;
}

namespace engine
{

struct ResizableTextureDesc
{
	wgpu::TextureFormat format = wgpu::TextureFormat::Depth24Plus;
	renderer::TextureUsage usage = renderer::TextureUsage::RenderTarget;
	std::string label = {};
};

// Texture that auto-resizes when dimensions change.
// Useful for depth buffers, intermediate render targets, etc.
class ResizableTexture
{
public:
	explicit ResizableTexture(renderer::Device& device,
		const ResizableTextureDesc& desc = {});
	~ResizableTexture() = default;

	// Non-copyable.
	ResizableTexture(const ResizableTexture&) = delete;
	ResizableTexture& operator=(const ResizableTexture&) = delete;

	// Moveable.
	ResizableTexture(ResizableTexture&& other) noexcept;
	ResizableTexture& operator=(ResizableTexture&& other) noexcept;

	// Resize if dimensions changed.
	// Returns true if recreated.
	bool resize(uint32_t width, uint32_t height);

	// Getters.
	[[nodiscard]] renderer::Texture& texture() { return texture_; }
	[[nodiscard]] const renderer::Texture& texture() const { return texture_; }

private:
	renderer::Device* device_ = nullptr;

	renderer::Texture texture_;

	wgpu::TextureFormat format_;
	renderer::TextureUsage usage_;
	std::string label_;
};

} // namespace engine
