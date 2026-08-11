#pragma once

#include <cstdint>

#include <webgpu/webgpu_cpp.h>
#include <entt/entt.hpp>

#include "engine/Type.hpp"
#include "engine/ObjectPlugin.hpp"

namespace engine
{

class Engine;

enum class VisibilityTransitionState
{
	None,
	In,
	Out
};

struct VisibilityTransition
{
	VisibilityTransitionState state = VisibilityTransitionState::None;
	float percentage = 1.0f;
};

// Per-object state that only makes sense within a specific view.
struct VisibleObject
{
	VisibilityTransition transition{};
};

// Main-world per-view store: for one camera, the VisibleObject of each object
// visible in it. It is a (view, object) relation, so it lives on the camera
// keyed by object - never as a component on the object itself.
struct VisibleObjects
{
	entt::dense_map<entt::entity, VisibleObject> byEntity;
};

// Render-world counterpart: the VisibleObject extracted per object (keyed by
// its render entity), plus the byte offset each was packed to in the
// VisibleObjectGpu buffer (filled during prepare, used as the draw's dynamic
// offset alongside ObjectIndex::offset()).
struct RenderVisibleObjects
{
	entt::dense_map<entt::entity, VisibleObject> byEntity;
	entt::dense_map<entt::entity, std::uint32_t> offset;
};

struct alignas(256) VisibleObjectGpu
{
	uint32_t transitionState = 0u; // VisibilityTransitionState::None
	float transitionPercentage = 1.0f;
};
static_assert(sizeof(VisibleObjectGpu) % 256 == 0);

struct VisibleObjectBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<VisibleObjectBindGroup>(),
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
			},
			wgpu::BindGroupLayoutEntry{
				.binding = 2,
				.visibility = wgpu::ShaderStage::Vertex |
					wgpu::ShaderStage::Fragment | wgpu::ShaderStage::Compute,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::ReadOnlyStorage,
					.hasDynamicOffset = true,
					.minBindingSize = sizeof(VisibleObjectGpu),
				},
			}
		}
	};

	wgpu::Buffer currentObjectBuffer;
	wgpu::Buffer currentVisibleObjectBuffer;

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct VisibleObjectPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine