#pragma once

#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"

namespace renderer
{

struct RenderGraphTextureDesc
{
	wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
	TextureUsage usage = TextureUsage::RenderTarget;
	uint32_t width = 0;
	uint32_t height = 0;
};

struct RenderGraphTexture
{
	RenderGraphTextureDesc desc; // transient set this
	Texture texture;
	wgpu::TextureView view; // imported set this

	void create(Device& device)
	{
		texture = device.createTexture({
			.width = desc.width,
			.height = desc.height,
			.format = desc.format,
			.usage = desc.usage
		});
		view = texture.createView();
	}

	void destroy()
	{
		view = {};
		texture = {};
	}
};

} // namespace renderer
