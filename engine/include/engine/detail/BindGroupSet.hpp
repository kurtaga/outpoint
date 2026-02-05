#pragma once

#include <span>
#include <cstdint>

#include "renderer/BindGroup.hpp"
#include "renderer/BindGroupLayout.hpp"

namespace renderer
{
class Device;
}

namespace engine
{

// Owns a bind group layout and its corresponding bind group.
// Layout is immutable after construction.
// Bind group can be rebuilt when resources change.
class BindGroupSet
{
public:
	BindGroupSet(renderer::Device& device,
		renderer::BindGroupLayoutDesc layoutDesc);
	~BindGroupSet();

	// Non-copyable.
	BindGroupSet(const BindGroupSet&) = delete;
	BindGroupSet& operator=(const BindGroupSet&) = delete;

	// Moveable.
	BindGroupSet(BindGroupSet&& other) noexcept;
	BindGroupSet& operator=(BindGroupSet&& other) noexcept;

	// (Re)build the bind group with given resources.
	void build(const renderer::BindGroupDesc& desc);

	// Bind to encoder with optional dynamic offsets.
	void bind(wgpu::RenderPassEncoder& encoder, uint32_t group,
		std::span<const uint32_t> dynamicOffsets = {}) const;
	void bind(wgpu::ComputePassEncoder& encoder, uint32_t group,
		std::span<const uint32_t> dynamicOffsets = {}) const;

	// Getters
	[[nodiscard]] const renderer::BindGroupLayout& layout() const { return layout_; }
	[[nodiscard]] const renderer::BindGroup& group() const { return group_; }

private:
	renderer::Device* device_ = nullptr; // pointer, so it is moveable

	renderer::BindGroupLayout layout_;
	renderer::BindGroup group_;
};

} // namespace engine
