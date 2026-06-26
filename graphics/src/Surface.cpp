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
		.device = static_cast<wgpu::Device>(device),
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
	OP_CHECK(isConfigured_);

	wgpu::SurfaceTexture surfaceTexture;
	surface_.GetCurrentTexture(&surfaceTexture);

	OP_CHECK(
		surfaceTexture.status ==
			wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal ||
		surfaceTexture.status ==
			wgpu::SurfaceGetCurrentTextureStatus::SuccessSuboptimal
		);

	return surfaceTexture.texture;
}

void Surface::present()
{
	OP_CHECK(isConfigured_);

	surface_.Present();
}

} // namespace graphics
