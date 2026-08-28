#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <entt/entt.hpp>

#include "engine/StartupSchedules.hpp"
#include "graphics/CommandEncoder.hpp"
#include "graphics/PipelineCache.hpp"

namespace core
{

class FileSystem;

} // namespace core

namespace engine
{

class Engine;

// World tag.
struct Render
{
};

// Frame schedule tags.

// Extract schedule tag in ExtractPlugin.hpp

struct Prepare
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

struct RenderFrameCount
{
	std::uint64_t value = 0;
};

namespace shader_source
{

// Load this shader source into assets, and recursively walk
// all its includes to add them as well.
void load(entt::registry& registry, const std::string& uri);

} // namespace shader_source


struct RenderPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine