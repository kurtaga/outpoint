#include "graphics/Surface.hpp"

#include "core/Assert.hpp"
#include "core/Log.hpp"

#include "graphics/Device.hpp"

namespace graphics
{

bool Surface::configure(Device& device, const SurfaceConfig& config)
{
	OP_CHECK(config.width != 0 && config.height != 0);

	if (config == config_)
	{
		return false;
	}

	wgpu::SurfaceConfiguration wgpuConfig{
		.device = device.wgpu(),
		.format = config.format,
		.usage = wgpu::TextureUsage::RenderAttachment,
		.width = config.width,
		.height = config.height,
		// "alphaMode" is whether the window is treated as solid or transparent.
		.alphaMode = wgpu::CompositeAlphaMode::Opaque,
		.presentMode = config.presentMode,
	};

	surface_.Configure(&wgpuConfig);

	isConfigured_ = true;

	config_ = config; // save the config

	OP_LOG_INFO("configured surface: {}x{} format={}",
		config.width, config.height, static_cast<int>(config.format));

	return true;
}

wgpu::Texture Surface::currentTexture()
{
	OP_CHECK(isConfigured_ && "Surface not configured");

	wgpu::SurfaceTexture surfaceTexture;
	surface_.GetCurrentTexture(&surfaceTexture);

	switch (surfaceTexture.status)
	{
		case wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal:
		case wgpu::SurfaceGetCurrentTextureStatus::SuccessSuboptimal:
			return surfaceTexture.texture;
		case wgpu::SurfaceGetCurrentTextureStatus::Timeout:
		case wgpu::SurfaceGetCurrentTextureStatus::Outdated:
			// TODO: we should probably re-configure the surface here.
			return wgpu::Texture{ nullptr };
		case wgpu::SurfaceGetCurrentTextureStatus::Lost:
		case wgpu::SurfaceGetCurrentTextureStatus::Error:
			OP_CHECK(false && "Failed to get current texture");
			return wgpu::Texture{ nullptr };
	}

	// TODO: handle this gracefully.
	OP_CHECK(surfaceTexture.status ==
		wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal ||
		surfaceTexture.status ==
			wgpu::SurfaceGetCurrentTextureStatus::SuccessSuboptimal);

	return surfaceTexture.texture;
}

void Surface::present()
{
	OP_CHECK(isConfigured_ && "Surface not configured");

	// On the web the browser presents the canvas automatically when control
	// returns to the event loop; calling Present() is unnecessary (and skipped
	// by convention, matching the cross-platform WebGPU examples).
#ifndef __EMSCRIPTEN__
	surface_.Present();
#endif
}

} // namespace graphics