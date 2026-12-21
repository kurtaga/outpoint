#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <span>
#include <utility>
#include <variant>
#include <vector>

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "core/Assert.hpp"
#include "graphics/Resource.hpp"

namespace engine
{

class Engine;

struct Readback
{
	std::variant<wgpu::Buffer, wgpu::Texture> source;

	// TODO: deeply understand why entt::any better than std::any.
	entt::any data;

	graphics::Resource<wgpu::Buffer> buffer;
};

struct Readbacks
{
	// TODO: call to a request should somehow be before prepare_staging_buffers.
	void request(
		std::variant<wgpu::Buffer, wgpu::Texture> source, entt::any data = {})
	{
		toStage.push_back(Readback{
			.source = std::move(source),
			.data = std::move(data),
		});
	}

	std::vector<Readback> toStage;
	std::vector<Readback> toMap;
	std::vector<Readback> mapping; // not yet fully mapped (handed to the CPU)
};

struct ReadbackCompleteEvent
{
	entt::any data;
	std::span<const std::byte> bytes;

	// Textures only.
	std::uint32_t width = 0;
	std::uint32_t height = 0;
	std::uint32_t bytesPerRow = 0;
};

struct ReadbackPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
