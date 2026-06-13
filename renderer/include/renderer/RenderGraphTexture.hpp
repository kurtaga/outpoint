#pragma once

#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"
#include "renderer/Texture.hpp"
#include "renderer/TexturePool.hpp"

namespace renderer
{

struct RenderGraphTexture
{
	// Transient: realized from the pool in create() (keyed on desc).
	// Imported: caller sets view directly (desc carries format etc.).
	TextureDesc desc;
	wgpu::TextureView view;

	wgpu::Color clearColor = { 0.0, 0.0, 0.0, 1.0 };
	float clearDepth = 1.0;

	// Transient lifecycle. The pool is the allocator seam: create() borrows a
	// texture, the pass uses it, destroy() returns it. The pool owns it across
	// frames, so the node only holds the view.
	void create(TexturePool& pool, Device& device)
	{
		view = pool.acquire(device, desc);
	}

	void destroy(TexturePool& pool)
	{
		pool.release(desc, view);
		view = {};
	}
};

} // namespace renderer
