#pragma once

#include <webgpu/webgpu_cpp.h>

#include "graphics/Descriptors.hpp"

namespace engine
{

class Engine;

struct RenderFrame
{
	double elapsedSec = 0.0f;
	double deltaSec = 0.0f;
	std::uint64_t count = 0;
};

struct alignas(16) RenderFrameGpu
{
	float wrappedElapsedSec = 0.0f;
	float deltaSec = 0.0f;
	std::uint32_t count = 0;
	float _pad0 = 0.0f;
};
static_assert(sizeof(RenderFrameGpu) % 16 == 0);

struct RenderFrameBindGroupEntry
{
	static constexpr wgpu::BindGroupLayoutEntry LAYOUT =
		graphics::layout_entry::uniform(0, wgpu::ShaderStage::Vertex |
			wgpu::ShaderStage::Fragment | wgpu::ShaderStage::Compute,
			sizeof(RenderFrameGpu));

	wgpu::BindGroupEntry bindGroupEntry;

	operator wgpu::BindGroupEntry() const { return bindGroupEntry; }
};

struct RenderFramePlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine