#pragma once

#include <array>
#include <cstdint>

#include <glm/glm.hpp>

#include "renderer/Device.hpp"
#include "renderer/BindGroupLayoutCache.hpp"

namespace engine
{

class Engine;

struct Object
{
};

struct ExtractedObject
{
	glm::dmat4 worldMatrix{ 1.0 };
};

struct ObjectUniform
{
	glm::mat4 modelMatrix{ 1.0f }; // model -> world
};
static_assert(sizeof(ObjectUniform) % 16 == 0);

struct ObjectOffset
{
	uint32_t value = 0;
};

inline const renderer::BindGroupLayoutDescriptor OBJECT_LAYOUT_DESC = {
	.label = "object",
	.entries = {
		wgpu::BindGroupLayoutEntry{
			.binding = 0,
			.visibility = wgpu::ShaderStage::Vertex,
			.buffer = wgpu::BufferBindingLayout{
				.type = wgpu::BufferBindingType::Uniform,
				.hasDynamicOffset = true,
				.minBindingSize = sizeof(ObjectUniform),
			}
		}
	}
};

struct ObjectBindGroup
{
	wgpu::BindGroup group;
};

struct ObjectPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
