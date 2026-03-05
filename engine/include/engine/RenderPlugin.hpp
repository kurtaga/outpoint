#pragma once

#include <cstdint>

#include "renderer/Surface.hpp"
#include "renderer/Texture.hpp"
#include "engine/ExtractPlugin.hpp"

namespace engine
{

class Engine;

// World tag.
struct Render
{
};

// Stages.
struct Extract
{
};

struct Prepare
{
};

struct Queue
{
};

struct PreDraw
{
};

struct Draw
{
};

struct PostDraw
{
};

struct Present
{
};

// Components.
struct Temporary
{
};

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

	renderer::Surface surface;
};

struct ColorTarget
{
	wgpu::TextureView view;
	wgpu::TextureFormat format;
	uint32_t width;
	uint32_t height;
};

struct DepthTarget
{
	static constexpr bool in_place_delete = true;

	renderer::Texture texture;
};

template <typename T>
struct Offset
{
	uint32_t offset = 0;
};

struct RenderPlugin
{
	void build(Engine& engine);

	void finish(Engine& engine);
};

} // namespace engine
