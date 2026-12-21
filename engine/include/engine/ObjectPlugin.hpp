#pragma once

#include <array>
#include <cstdint>

#include <glm/glm.hpp>

#include "engine/HighLowVec3Gpu.hpp"
#include "graphics/BindGroup.hpp"
#include "graphics/Device.hpp"

namespace engine
{

class Engine;

// Entity with this tag component will get its world transform
// automatically extracted.
struct Object
{
};

struct ExtractedObject
{
	glm::dmat4 localToWorld{1.0}; // double
};

struct alignas(256) ObjectGpu
{
	HighLowVec3Gpu translation;

	// NOTE: glm::mat3's columns are 12-byte,
	// but WGSL pads every vec3 to 16 bytes.
	// glm::mat4's columns are already 16-byte, so we use it instead,
	// and leave its translation column unused (translation encoded above).
	glm::mat4 localToWorldLinear{1.0f}; // rotation and scale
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

inline const graphics::BindGroupLayoutDescriptor OBJECT_SINGLE_LAYOUT = {
	.label = "object_single",
	.entries =
		{
			graphics::layout_entry::storage(0,
				wgpu::ShaderStage::Vertex | wgpu::ShaderStage::Compute,
				/*isReadOnly=*/true, sizeof(ObjectGpu),
				/*hasDynamicOffset=*/true),
		},
};

struct ObjectBindGroups
{
	// Each draw call selects its single object with a dynamic offset.
	graphics::BindGroup single;
};

struct ObjectPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
