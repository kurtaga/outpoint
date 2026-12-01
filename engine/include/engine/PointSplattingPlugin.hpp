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

// Used also by SurfaceSplattingPlugin.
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

struct PointSplattingParameters
{
	float minSize = 0.5f; // square's minimum half side
	float distanceSizeGrowthFactor = 0.002f;
};

// Used also by SurfaceSplattingPlugin.
void draw_points(entt::registry& registry,
	const wgpu::RenderPassEncoder& passEncoder,
	ViewVisibleEntities& visibleEntities);

struct PointSplattingPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine