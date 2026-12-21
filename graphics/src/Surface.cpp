#include "graphics/Surface.hpp"

#include "core/Assert.hpp"
#include "core/Log.hpp"

#include "graphics/Device.hpp"

namespace graphics
{

namespace // anonymous
{

// FIXME: we have to take into account SRgb gamma encodings everywhere.
wgpu::TextureFormat query_preferred_format(
	const wgpu::Surface& surface, const wgpu::Adapter& adapter)
{
	wgpu::SurfaceCapabilities capabilities;
	surface.GetCapabilities(adapter, &capabilities);

	OP_CHECK(capabilities.formatCount > 0 && "Surface supports no formats");

	return capabilities.formats[0];
}

} // anonymous namespace

bool Surface::configure(Device& device, const SurfaceConfig& config)
{
	OP_CHECK(config.width != 0 && config.height != 0);

	if (config == config_)
	{
		return false;
	}

	if (preferredFormat_ == wgpu::TextureFormat::Undefined)
	{
		preferredFormat_ = query_preferred_format(surface_, device.adapter());
	}

	const wgpu::TextureFormat format =
		config.format != wgpu::TextureFormat::Undefined ? config.format
														: preferredFormat_;

	const wgpu::SurfaceConfiguration wgpuConfig{
		.device = device.wgpu().Get(),
		.format = format,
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

	OP_LOG_INFO("configured surface: {}x{} format={}", config.width,
		config.height, static_cast<int>(format));

	return true;
}

wgpu::Texture Surface::currentTexture() const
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
			return wgpu::Texture{nullptr};
		case wgpu::SurfaceGetCurrentTextureStatus::Lost:
		case wgpu::SurfaceGetCurrentTextureStatus::Error:
			OP_CHECK(false && "Failed to get current texture");
			return wgpu::Texture{nullptr};
	}

	// TODO: handle this gracefully.
	OP_CHECK(surfaceTexture.status ==
			wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal ||
		surfaceTexture.status ==
			wgpu::SurfaceGetCurrentTextureStatus::SuccessSuboptimal);

	return surfaceTexture.texture;
}

void Surface::present() const
{
	OP_CHECK(isConfigured_ && "Surface not configured");

#if !defined(__EMSCRIPTEN__)
	// Web browser presents the canvas automatically
	// once control returns to the event loop.
	surface_.Present();
#endif // !__EMSCRIPTEN__
}

} // namespace graphics
