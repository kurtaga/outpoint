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

	wgpu::SurfaceConfiguration wgpuConfig{};
	wgpuConfig.device = static_cast<wgpu::Device>(device);
	wgpuConfig.format = config.format;
	wgpuConfig.width = config.width;
	wgpuConfig.height = config.height;
	wgpuConfig.presentMode = config.presentMode;
	// "alphaMode" is whether the window is treated as solid or transparent.
	wgpuConfig.alphaMode = wgpu::CompositeAlphaMode::Opaque;
	wgpuConfig.usage = wgpu::TextureUsage::RenderAttachment;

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
