#pragma once

#include <cstddef>

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "graphics/Descriptors.hpp"
#include "engine/Engine.hpp"
#include "engine/Type.hpp"
#include "engine/PointCloudPlugin.hpp"

namespace engine
{

struct ViewVisibleEntities;

struct PointSplattingParameters
{
	float minSize = 0.25f; // square's minimum half side
	float distanceSizeGrowthFactor = 0.0015f;
};

// TODO: PointsBindGroup and draw_points are used
// also by SurfaceSplattingPlugin. Think about refactoring this.
struct PointsBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<PointsBindGroup>(),
		.entries = {
			graphics::layout_entry::storage(0, wgpu::ShaderStage::Vertex,
				/*isReadOnly=*/true),
		},
	};

	wgpu::Buffer buffer;
	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

void draw_points(entt::registry& registry,
	const wgpu::RenderPassEncoder& passEncoder,
	ViewVisibleEntities& visibleEntities);

struct PointSplattingPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine