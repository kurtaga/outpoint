#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

class Buffer;
class Texture;
class Sampler;

// A bind group is the actual binding of GPU resources to shader slots.
// If BindGroupLayout is a schema/contract, BindGroup is an instance with
// real resources attached.
//
// When you call pass.SetBindGroup() during rendering, you're telling the GPU
// "for the next draw call, use these specific buffers/textures/samplers
// at the binding slots defined by the layout."
// Usual organization of bind groups by update frequency:
// - @group(0): per-frame (camera, time, global lighting)
// - @group(1): per-material (textures, material properties)
// - @group(2): per-object: (model transform, object ID)
// This minimizes state changes: you only rebind what actually changed.

// Descriptor for creating a bind group.
// The layout is passed separately to createBindGroup().
// Non-owning view - caller must keep entries alive during creation.
struct BindGroupDesc
{
	std::span<const wgpu::BindGroupEntry> entries;
	std::string_view label = {};
};

// Helper functions for constructing bind group entries.
// These extract the underlying wgpu handles from our wrapper types.
// Usage:
// device.createBindGroup(layout, {
//     .entries = {
//         bg::buffer(0, cameraBuffer),
//         bg::texture(1, diffuseTexture),
//         bg::sampler(2, linearSampler),
//     },
//     .label = "MaterialBindGroup"
// });
namespace bg
{

// Bind a buffer (or subrange) to a slot.
// size = 0 means "from offset to end of buffer".
// For dynamic offset buffers, you can bind a large buffer here and then
// pass different offsets when calling SetBindGroup() during rendering.
wgpu::BindGroupEntry buffer(uint32_t binding, const Buffer& buffer,
	uint64_t offset = 0, uint64_t size = 0);

// Bind a sampler to a slot.
wgpu::BindGroupEntry sampler(uint32_t binding, const Sampler& sampler);

// Bind a pre-created texture view to a slot.
// Call .createView() on a texture to get the default view.
wgpu::BindGroupEntry texture(uint32_t binding, wgpu::TextureView view);

} // namespace bg

// Thin wrapper around wgpu::BindGroup.
// Created via Device::createBindGroup().
// Copyable - wgpu handles are reference-counted internally.
class BindGroup
{
public:
	BindGroup() = default;
	BindGroup(wgpu::BindGroup handle, std::string label);
	~BindGroup() = default;

	// Copyable (wgpu handles are ref-counted).
	BindGroup(const BindGroup& other) = default;
	BindGroup& operator=(const BindGroup& other) = default;

	// Moveable.
	BindGroup(BindGroup&& other) noexcept = default;
	BindGroup& operator=(BindGroup&& other) noexcept = default;

	explicit operator bool() const { return static_cast<bool>(bindGroup_); }

	[[nodiscard]] wgpu::BindGroup& handle() { return bindGroup_; }
	[[nodiscard]] const wgpu::BindGroup& handle() const { return bindGroup_; }
	[[nodiscard]] const std::string& label() const { return label_; }

private:
	wgpu::BindGroup bindGroup_;
	std::string label_;
};

} // namespace renderer
