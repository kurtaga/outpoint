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
}