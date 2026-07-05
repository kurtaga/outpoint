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
#include "graphics/Wgsl.hpp"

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
	using result_type = std::shared_ptr<graphics::ShaderModuleKey>;

	result_type operator()(const std::filesystem::path& path) const
	{
		std::string code = graphics::wgsl::loadFromFile(path);
		const std::size_t hash = std::hash<std::string_view>{}(code);

		return std::make_shared<graphics::ShaderModuleKey>(
			graphics::ShaderModuleKey{
				.code = std::move(code),
				.hash = hash,
			});
	}
};

struct RenderPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine