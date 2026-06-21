#pragma once

#include <cstdint>
#include <memory>

#include <entt/entt.hpp>

#include "platform/Window.hpp"
#include "renderer/Surface.hpp"

namespace engine
{

class Engine;

struct ExtractedWindow
{
	renderer::SurfaceWindowHandle agnosticHandle;

	uint32_t width = 0;
	uint32_t height = 0;

	bool isPrimary = false;
};

struct WindowSurface
{
	static constexpr bool in_place_delete = true;

	std::shared_ptr<platform::Window> window; // keep alive
	renderer::Surface surface;
};

struct SwapchainTarget
{
	static constexpr bool in_place_delete = true;

	wgpu::Texture texture;
	wgpu::TextureView view;
};

inline constexpr wgpu::TextureFormat DEPTH_FORMAT =
	wgpu::TextureFormat::Depth32Float;

struct DepthTarget
{
	static constexpr bool in_place_delete = true;

	wgpu::Texture texture;
	wgpu::TextureView view;
};

struct SurfacePlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
