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
#include "engine/DrawContext.hpp"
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
struct Extract
{
};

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

struct RenderPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine