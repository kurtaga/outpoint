#pragma once

#include <cstdint>
#include <stdexcept>
#include <iostream>

#include <webgpu/webgpu_cpp.h>

#include "renderer/WgpuContext.hpp"
#include "renderer/RenderTarget.hpp"
#include "renderer/WgpuContext.hpp"

namespace renderer
{
	class SwapchainTarget : public RenderTarget, public rrc::Representation
	{
	public:

		SwapchainTarget(WgpuContext& wgpu, void* hwnd, void* hinstance)
		{
			createSurface(wgpu.instance(), hwnd, hinstance);
			//createDepthTexture(allocator);
		}

		void createSurface(const wgpu::Instance& wgpuInstance, void* hwnd, void* hinstance)
		{
			wgpu::SurfaceSourceWindowsHWND hwndDesc{};

			hwndDesc.hwnd = hwnd;
			hwndDesc.hinstance = hinstance;

			wgpu::SurfaceDescriptor surfaceDesc{};
			surfaceDesc.nextInChain = reinterpret_cast<wgpu::ChainedStruct*>(&hwndDesc);

			surface_ = wgpuInstance.CreateSurface(&surfaceDesc);

			if (!surface_)
			{
				throw std::runtime_error("Failed to create WebGPU surface");
			}

			std::cout << "Created WebGPU surface (" << surface_.Get() << ") for HWND: " << hwnd << std::endl;
		}

		void configureSurface(const wgpu::Device& device, uint32_t width, uint32_t height, wgpu::TextureFormat format = wgpu::TextureFormat::BGRA8Unorm)
		{
			width_ = width;
			height_ = height;

			surfaceConfig_.device = device;
			surfaceConfig_.format = format;
			surfaceConfig_.width = width_;
			surfaceConfig_.height = height_;
			surfaceConfig_.usage = wgpu::TextureUsage::RenderAttachment;
			surfaceConfig_.presentMode = wgpu::PresentMode::Fifo;
			surfaceConfig_.alphaMode = wgpu::CompositeAlphaMode::Auto;

			surface_.Configure(&surfaceConfig_);

			createDepthTexture(device);
		}

		RenderTargetTextures acquire() override
		{
			wgpu::SurfaceTexture surfaceTexture;
			surface_.GetCurrentTexture(&surfaceTexture);

			if (surfaceTexture.status != wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal)
			{
				surface_.Configure(&surfaceConfig_); // try to reconfigure
				throw std::runtime_error("Failed to acquire surface texture");
			}

			// Build the color target
			Texture color{
				surfaceTexture.texture,
				surfaceConfig_.format,
				surfaceConfig_.width,
				surfaceConfig_.height,
				surfaceConfig_.usage,
				"SwapchainColor"
			};

			RenderTargetTextures textures{
				.colors = { color },
				.depth = depthTexture_
			};

			return textures;
		};

		void present() const override
		{
			surface_.Present();
		}

		uint32_t width() const override { return width_; }
		uint32_t height() const override { return height_; }

		std::vector<wgpu::TextureFormat> colorFormats() const override { return { surfaceConfig_.format }; }
		std::optional<wgpu::TextureFormat> depthFormat() const override { return wgpu::TextureFormat::Depth24Plus; } // Swapchain has no built-in depth buffer

		wgpu::Surface& surface() { return surface_; }



	private:
		void createDepthTexture(const wgpu::Device& device)
		{
			wgpu::TextureDescriptor desc{};
			desc.size.width = surfaceConfig_.width;
			desc.size.height = surfaceConfig_.height;
			desc.size.depthOrArrayLayers = 1;
			desc.format = wgpu::TextureFormat::Depth24Plus;
			desc.usage = wgpu::TextureUsage::RenderAttachment;
			desc.mipLevelCount = 1;
			desc.sampleCount = 1;
			desc.dimension = wgpu::TextureDimension::e2D;
			desc.label = "SwapchainDepth";

			depthTexture_ = Texture(device.CreateTexture(&desc),
				desc.format,
				surfaceConfig_.width,
				surfaceConfig_.height,
				desc.usage,
				"SwapchainDepth");
		}

		Texture depthTexture_;

		wgpu::Surface surface_;
		wgpu::SurfaceConfiguration surfaceConfig_;


		uint32_t width_;
		uint32_t height_;

	};
}