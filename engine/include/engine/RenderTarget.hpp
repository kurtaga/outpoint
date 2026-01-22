#pragma once

#include <cstdint>
#include <optional>

#include <webgpu/webgpu_cpp.h>

namespace engine
{
	
struct RenderTarget
{
	wgpu::TextureView color;
	std::optional<wgpu::TextureView> depth;

	uint32_t width = 0;
	uint32_t height = 0;
};

} // namespace engine