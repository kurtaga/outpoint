#pragma once

#include <array>
#include <cstdint>

#include <glm/glm.hpp>

#include "graphics/Device.hpp"
#include "graphics/Descriptors.hpp"
#include "engine/Type.hpp"

namespace engine
{

class Engine;

// Entity with this tag component will get its global transform
// automatically extracted.
struct Object
{
};

struct ExtractedObject
{
	glm::dmat4 localToWorldMatrix{ 1.0 }; // double
};

struct alignas(256) ObjectGpu
{
	glm::mat4 localToWorldMatrix{ 1.0f }; // float
};
static_assert(sizeof(ObjectGpu) % 256 == 0);

struct ObjectIndex
{
	uint32_t index = 0;

	operator uint32_t() const { return index; }

	// TODO: check if its % 256 at compile time.
	[[nodiscard]] constexpr uint32_t offset() const
	{
		return index * static_cast<uint32_t>(sizeof(ObjectGpu));
	}
};

struct ObjectsBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<ObjectsBindGroup>(),
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Vertex |
					wgpu::ShaderStage::Compute,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::ReadOnlyStorage,
					.minBindingSize = sizeof(ObjectGpu),
				}
			}
		}
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct ObjectBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<ObjectBindGroup>(),
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Vertex |
					wgpu::ShaderStage::Compute,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::ReadOnlyStorage,
					.hasDynamicOffset = true,
					.minBindingSize = sizeof(ObjectGpu),
				}
			}
		}
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct ObjectPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine