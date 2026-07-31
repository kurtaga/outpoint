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
	glm::dmat4 localToWorld{ 1.0 }; // double
};

struct alignas(256) ObjectGpu
{
	glm::vec3 translationHigh{ 0.0 };
	float _pad0 = 0.0f;
	glm::vec3 translationLow{ 0.0 };
	float _pad1 = 0.0f;

	// NOTE: glm::mat3's columns are 12-byte,
	// but WGSL pads every vec3 to 16 bytes.
	// glm::mat4's columns are already 16-byte, so we use it instead,
	// and leave its translation column unused (translation encoded above).
	glm::mat4 localToWorldLinear{ 1.0f }; // rotation and scale
};
static_assert(sizeof(ObjectGpu) % 256 == 0);

struct ObjectIndex
{
	std::uint32_t index = 0;

	operator std::uint32_t() const { return index; }

	// TODO: check if offset is % 256 at compile time.
	[[nodiscard]] constexpr std::uint32_t offset() const
	{
		return index * static_cast<std::uint32_t>(sizeof(ObjectGpu));
	}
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

	wgpu::Buffer currentBuffer;

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

// ObjectBindGroup above binds a single object via a dynamic offset.
// ObjectsBindGroup below bind the entire object buffer as a storage array,
// indexable by object index.
// That enables GPU-driven rendering - instanced draws where
// instance i reads objects[i], compute passes that cull or build draw lists
// over all objects at once, and multi-draw indirect.
// Bring it back if/when needed.
// struct ObjectsBindGroup
// {
// 	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
// 		.label = type::label<ObjectsBindGroup>(),
// 		.entries = {
// 			wgpu::BindGroupLayoutEntry{
// 				.binding = 0,
// 				.visibility = wgpu::ShaderStage::Vertex |
// 					wgpu::ShaderStage::Compute,
// 				.buffer = wgpu::BufferBindingLayout{
// 					.type = wgpu::BufferBindingType::ReadOnlyStorage,
// 					.minBindingSize = sizeof(ObjectGpu),
// 				}
// 			}
// 		}
// 	};
//
//
// 	wgpu::BindGroup bindGroup;
//
// 	operator wgpu::BindGroup() const { return bindGroup; }
// };


struct ObjectPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine