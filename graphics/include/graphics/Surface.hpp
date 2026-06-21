#pragma once

#include <cstdint>

#include <webgpu/webgpu_cpp.h>

namespace graphics
{

class Device;

// Platform-agnostic window handle for surface creation.
struct SurfaceWindowHandle
{
	// HWND on Windows, NSWindow* on macOS, etc.
	void* window = nullptr;
	// HINSTANCE on Windows, nullptr on macOS.
	void* display = nullptr;
};

// Input to the Surface::configure method.
struct SurfaceConfig
{
	uint32_t width = 0;
	uint32_t height = 0;
	// TODO: query surface capabilities and pick the supported format.
	wgpu::TextureFormat format = wgpu::TextureFormat::BGRA8Unorm;
	// TODO: research other present modes (such as Immediate
	// and Mailbox - lower latency?).
	wgpu::PresentMode presentMode = wgpu::PresentMode::Fifo; // VSync on.

	bool operator==(const SurfaceConfig&) const = default;
};

struct SurfaceResize
{
	uint32_t width = 0;
	uint32_t height = 0;
};

class Surface
{
public:
	explicit Surface(wgpu::Surface surface)
		: surface_(surface)
	{
	}

	// Configure the surface.
	// Must be called before Surface::currentTexture.
	[[nodiscard]] bool configure(Device& device, const SurfaceConfig& config);

	// Get ready for rendering texture for the current frame.
	// Call Surface::present after rendering to it.
	[[nodiscard]] wgpu::Texture currentTexture();

	// Present the current frame to the window.
	void present();

	// Getters.
	[[nodiscard]] bool isConfigured() const { return isConfigured_; }
	[[nodiscard]] const SurfaceConfig& config() const { return config_; }

private:
	wgpu::Surface surface_;
	SurfaceConfig config_; // current config
	bool isConfigured_ = false;
};

} // namespace graphics
