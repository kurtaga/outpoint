#pragma once

#include <cstdint>
#include <stdexcept>
#include <iostream>

#include <webgpu/webgpu_cpp.h>

#include "renderer/RenderTarget.hpp"

namespace renderer
{
	class Device;
	class Allocator;
	class Surface;

	class SwapchainTarget : public RenderTarget
	{
	public:
		SwapchainTarget(Surface& surface)
			: surface_(surface)
		{
		}

		void configure(const Device& device, Allocator& allocator, uint32_t width, uint32_t height,
			wgpu::TextureFormat format = wgpu::TextureFormat::BGRA8Unorm);

		std::vector<Texture> colorTextures() override;
		std::optional<Texture>& depthTexture() override;

		void present() const override;

		// Getters
		Surface& surface() { return surface_; }
		std::vector<wgpu::TextureFormat> formats() const override { return { surfaceConfig_.format }; }
		uint32_t width() const override { return width_; }
		uint32_t height() const override { return height_; }

	private:
		Surface& surface_;
		wgpu::SurfaceConfiguration surfaceConfig_;

		std::optional<Texture> depthTexture_;

		uint32_t width_ = 0;
		uint32_t height_ = 0;
	};
}