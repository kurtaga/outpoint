#pragma once

#include <cstdint>
#include <stdexcept>
#include <iostream>

#include <webgpu/webgpu_cpp.h>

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
		}

		RenderTargetViews acquire() override
		{
			wgpu::SurfaceTexture surfaceTexture;
			surface_.GetCurrentTexture(&surfaceTexture);

			if (surfaceTexture.status != wgpu::SurfaceGetCurrentTextureStatus::SuccessOptimal)
			{
				surface_.Configure(&surfaceConfig_); // try to reconfigure
				throw std::runtime_error("Failed to acquire surface texture");
			}

			RenderTargetViews framebuffer{};
			framebuffer.colors.push_back(surfaceTexture.texture.CreateView());
			framebuffer.depth = nullptr;

			return framebuffer;
		};

		void present() const override
		{
			surface_.Present();
		}

		uint32_t width() const override { return width_; }
		uint32_t height() const override { return height_; }

		std::vector<wgpu::TextureFormat> colorFormats() const override { return { surfaceConfig_.format }; }
		std::optional<wgpu::TextureFormat> depthFormat() const override { return std::nullopt; } // Swapchain has no built-in depth buffer

		wgpu::Surface& surface() { return surface_; }



	private:
		wgpu::Surface surface_;
		wgpu::SurfaceConfiguration surfaceConfig_;

		uint32_t width_;
		uint32_t height_;
	};
}