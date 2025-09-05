#pragma once

#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "rrc/Representation.hpp"

namespace resources
{
	struct Framebuffer : public rrc::Representation
	{
		std::vector<wgpu::TextureView> colorAttachments;
		std::optional<wgpu::TextureView> depthAttachment;
	};

	struct TextureGpu : public rrc::Representation {
		wgpu::TextureView view;
		wgpu::TextureFormat format;
		uint32_t width, height;
		//uint32_t mipLevels;
	};
}