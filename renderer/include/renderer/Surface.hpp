#pragma once

#include <cstdint>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

class Device;
class WgpuInstance;

// Platform-agnostic window handle for surface creation.
struct SurfaceWindowHandle
{
	// HWND on Windows, NSWindow* on macOS, etc.
	void* window = nullptr;
	// HINSTANCE on Windows, nullptr on macOS.
	void* display = nullptr;
};

// Configuration for the swapchain.
struct SurfaceConfig
{
	uint32_t width = 0;
	uint32_t height = 0;
	// TODO: query surface capabilities and pick the supported format.
	wgpu::TextureFormat format = wgpu::TextureFormat::BGRA8Unorm;
	// TODO: research other present modes (such as Immediate
	// and Mailbox - lower latency?).
	wgpu::PresentMode presentMode = wgpu::PresentMode::Fifo; // VSync on.
};

struct SurfaceTarget
{
	wgpu::TextureView view;
	uint32_t width;
	uint32_t height;
	wgpu::TextureFormat format;
};

// Wraps a WebGPU surface (swapchain) for presenting to a window.
// Handles swapchain configuration, resizing, and frame presentation.
// Usage:
// auto texture = surface.acquireTexture();
// ... render to texture ...
// surface.present();
class Surface
{
public:
	Surface(WgpuInstance& instance, SurfaceWindowHandle handle);
	~Surface() = default;

	// Non-copyable.
	Surface(const Surface&) = delete;
	Surface& operator=(const Surface&) = delete;

	// Moveable.
	Surface(Surface&&) noexcept = default;
	Surface& operator=(Surface&&) noexcept = default;

	// Configure the swapchain. Must be called before acquireTexture().
	// Call again with new size when window resizes.
	void configure(Device& device, const SurfaceConfig& config);

	// Shorthand for configure() with just new dimensions (keeps format/presentMode).
	void resize(Device& device, uint32_t width, uint32_t height);

	// Get the texture for the current frame. Returns a view ready for rendering.
	// Must call present() after rendering to this texture.
	[[nodiscard]] wgpu::TextureView acquireTextureView();

	// Get the target for the current frame (texture iew + dimensions + format).
	[[nodiscard]] SurfaceTarget acquireTarget();

	// Present the current frame to the window.
	void present();

	// Getters.
	[[nodiscard]] uint32_t width() const { return config_.width; }
	[[nodiscard]] uint32_t height() const { return config_.height; }
	[[nodiscard]] wgpu::TextureFormat format() const { return config_.format; }
	[[nodiscard]] const SurfaceConfig& config() const { return config_; }

	[[nodiscard]] bool isConfigured() const { return configured_; }
	[[nodiscard]] wgpu::Surface& handle() { return surface_; }
	[[nodiscard]] const wgpu::Surface& handle() const { return surface_; }

private:

	wgpu::Surface surface_;
	SurfaceConfig config_;
	bool configured_ = false;
};

} // namespace renderer
