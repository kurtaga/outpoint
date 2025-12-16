#include "renderer/SwapchainTarget.hpp"

#include <cstdint>
#include <stdexcept>
#include <iostream>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Device.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/Surface.hpp"
#include "renderer/RenderTarget.hpp"

namespace renderer
{
	void SwapchainTarget::configure(const Device& device, Allocator& allocator, uint32_t width,
		uint32_t height, wgpu::TextureFormat format)
	{
		width_ = width;
		height_ = height;

		surfaceConfig_.device = device.handle();
		surfaceConfig_.format = format;
		surfaceConfig_.width = width_;
		surfaceConfig_.height = height_;
		// TODO: understand why can we here specify usage, isn't usage "hardcoded" for swapchain
		surfaceConfig_.usage = to_wgpu(TextureUsage::Swapchain);
		surfaceConfig_.presentMode = wgpu::PresentMode::Fifo;
		surfaceConfig_.alphaMode = wgpu::CompositeAlphaMode::Auto;

		surface_.handle().Configure(&surfaceConfig_);

		depthTexture_.emplace(
			allocator.createTexture({
				.width = width,
				.height = height,
				.format = wgpu::TextureFormat::Depth24Plus,
				.usage = TextureUsage::DepthTarget
				})
		);
	}

	std::vector<Texture> SwapchainTarget::colorTextures()
	{
		wgpu::SurfaceTexture surfaceTexture;
		surface_.handle().GetCurrentTexture(&surfaceTexture);

		if (surfaceTexture.status != wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal)
		{
			surface_.handle().Configure(&surfaceConfig_); // try to reconfigure
			throw std::runtime_error("Failed to acquire surface texture");
		}

		// Build the color target
		std::vector<Texture> textures;
		textures.reserve(1);
		textures.emplace_back(
			surfaceTexture.texture,
			TextureDesc{
				.width = surfaceConfig_.width,
				.height = surfaceConfig_.height,
				.format = surfaceConfig_.format,
				.usage = TextureUsage::Swapchain,
				.label = "SwapchainColor"
			}
		);

		return textures;
	};

	std::optional<Texture>& SwapchainTarget::depthTexture()
	{
		return depthTexture_;
	}

	void SwapchainTarget::present() const
	{
		surface_.handle().Present();
	}
}