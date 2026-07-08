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

#include "engine/StartupPhases.hpp"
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

// Frame phase tags.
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

struct DrawContext
{
	graphics::CommandEncoder encoder;
	uint64_t frameIndex = 0;
};

// In the header, as GpuDiagnosticPlugin needs to reference it for scheduling
// its system after submit_draw.
namespace systems
{

void end_draw(entt::registry& registry);

} // namespace systems

struct ShaderModuleKeyLoader
{
	const core::FileSystem& fileSystem;

	graphics::ShaderModuleKey operator()(std::string_view uri) const;
};

struct RenderPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine