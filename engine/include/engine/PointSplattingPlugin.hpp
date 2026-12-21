#pragma once

#include <cstddef>

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "engine/Engine.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "graphics/BindGroup.hpp"
#include "graphics/Descriptors.hpp"

namespace engine
{

struct ViewVisibleEntities;

struct PointSplattingParameters
{
	float minSize = 0.25f; // square's minimum half side
	float distanceSizeGrowthFactor = 0.0015f;
};

inline const graphics::BindGroupLayoutDescriptor
	POINT_SPLATTING_CLOUD_COMMON_LAYOUT = {
		.label = "point_splatting_cloud_common",
		.entries =
			{
				graphics::layout_entry::storage(0, wgpu::ShaderStage::Vertex,
					/*isReadOnly=*/true),
			},
};

// TODO: PointSplattingCloudBindGroups and draw_points are used
// also by SurfaceSplattingPlugin. Think about refactoring this.
struct PointSplattingCloudBindGroups
{
	graphics::BindGroup common;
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
