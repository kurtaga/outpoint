#pragma once

#include <cstdint>
#include <memory>

#include <entt/entt.hpp>

#include "math/Color.hpp"
#include "platform/Window.hpp"
#include "graphics/Surface.hpp"

namespace engine
{

class Engine;

struct ExtractedWindow
{
	graphics::SurfaceWindowHandle agnosticHandle;

	std::uint32_t width = 0;
	std::uint32_t height = 0;

	bool isPrimary = false;
	bool isMinimized = false;

	math::Color clearColor{};
};

struct WindowSurface
{
	static constexpr bool in_place_delete = true;

	std::shared_ptr<platform::Window> window; // keep alive
	graphics::Surface surface;
};

struct SurfaceTarget
{
	wgpu::Texture texture;
	wgpu::TextureView view;
};

struct SurfacePlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
