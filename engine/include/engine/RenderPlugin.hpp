#pragma once

#include <cstdint>

#include <entt/entt.hpp>

#include "platform/Window.hpp"
#include "renderer/Surface.hpp"
#include "renderer/Texture.hpp"
#include "renderer/Sampler.hpp"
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

struct Build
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

	std::shared_ptr<platform::Window> window; // keep alive
	renderer::Surface surface;
};

struct FinalTarget
{
	static constexpr bool in_place_delete = true;

	wgpu::TextureView view;
	wgpu::TextureFormat format;
	uint32_t width;
	uint32_t height;
};

struct RenderPlugin
{
	void build(Engine& engine);
};

namespace sampler
{

// Content-addressed: identical descs share one cached sampler, so callers
// never load by hand - they just ask for the desc they want.
const renderer::Sampler& get(entt::registry& registry,
	const renderer::SamplerDesc& desc);

} // namespace sampler

} // namespace engine
