#pragma once

#include <cstdint>
#include <utility>

#include <webgpu/webgpu_cpp.h>

namespace graphics
{

class Device;

// Platform-agnostic window handle for surface creation.
struct SurfaceWindowHandle
{
#if !defined(__EMSCRIPTEN__)
	// HWND on Windows, NSWindow* on macOS, etc.
	void* window = nullptr;
	// HINSTANCE on Windows, nullptr on macOS.
	void* display = nullptr;
#else  // __EMSCRIPTEN__
	const char* canvasSelector = nullptr;
#endif // !__EMSCRIPTEN__
};

// Input to the Surface::configure method.
struct SurfaceConfig
{
	std::uint32_t width = 0;
	std::uint32_t height = 0;
	// Undefined means the surface's preferred format.
	wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
	// TODO: query surface-supported present modes rather than hard-coding
	// (only Fifo is guaranteed available, prefer Mailbox when present).
	wgpu::PresentMode presentMode = wgpu::PresentMode::Fifo;

	bool operator==(const SurfaceConfig&) const = default;
};

class Surface
{
public:
	explicit Surface(wgpu::Surface surface)
		: surface_(std::move(surface))
	{
	}

	// Configure the surface.
	// Must be called before Surface::currentTexture.
	bool configure(Device& device, const SurfaceConfig& config);

	// Get ready for rendering texture for the current frame.
	// Call Surface::present after rendering to it.
	[[nodiscard]] wgpu::Texture currentTexture() const;

	// Present the current frame to the window.
	void present() const;

	// Getters.
	[[nodiscard]] bool isConfigured() const { return isConfigured_; }
	[[nodiscard]] const SurfaceConfig& config() const { return config_; }

private:
	wgpu::Surface surface_;

	SurfaceConfig config_; // current config

	// Queried once from the surface capabilities.
	wgpu::TextureFormat preferredFormat_ = wgpu::TextureFormat::Undefined;

	bool isConfigured_ = false;
};

} // namespace graphics
