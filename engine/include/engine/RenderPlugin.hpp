#pragma once

#include <cstddef>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include <entt/entt.hpp>

#include "engine/StartupPhases.hpp"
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
