#pragma once

#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"
#include "renderer/Texture.hpp"

namespace renderer
{

struct RenderGraphTexture
{
	TextureDesc desc; // transient set this
	Texture texture;
	wgpu::TextureView view; // imported set this
	wgpu::Color clearColor = { 0.0, 0.0, 0.0, 1.0 };
	float clearDepth = 1.0;

	// TODO: textures are (re)created and destroyed every frame.
	// There should be some kind of pooling behind it.
	void create(Device& device)
	{
		texture = device.createTexture(desc);
		view = texture.createView();
	}

	void destroy()
	{
		view = {};
		texture = {};
	}
};

} // namespace renderer
