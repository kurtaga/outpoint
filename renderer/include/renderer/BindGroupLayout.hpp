#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

// A bind group layout is a schema that describes what resources a shader
// expects at a particular bind group slot. A contract between
// your CPU code and GPU shaders.
// The layout describes this structure to the GPU before you bind any actual
// resources. It tells the GPU:
//  - how many bindings exist in this group,
//  - what type each binding is (uniform buffer, texture, sampler, etc.)
//  - which shader stages can access each binding (vertex, fragment, compute)
//  - size and format constraints.
// Why separate layouts from actual bindings?
// 1. Pipeline compilation: The GPU compiles shaders into a pipeline and
//    needs to know the resource layout at compile time. It uses this info
//    to allocate registers, optimize memory access patterns, etc.
// 2. Validation: The driver validates bind groups against their layout
//    once at creation time, not every draw call. This catches errors early.
// 3. Reuse: One layout can be shared across many bind groups and pipelines.
// Creating layouts involves driver work, so it is best to create them once
// at startup and cache them. Switching between bind groups that share a
// layout is very fast.
// Non-owning view - caller must keep entries alive during creation.

struct BindGroupLayoutDesc
{
	std::span<const wgpu::BindGroupLayoutEntry> entries;
	std::string_view label = {};
};

// Helper functions for constructing layout entries.
// Saves you from manually filling out wgpu::BindGroupLayoutEntry structs.
// Usage:
// device.createBindGroupLayout({
//     .entries = {
//         bgl::uniform(0, wgpu::ShaderStage::Vertex),
//         bgl::texture_2D(1, wgpu::ShaderStage::Fragment),
//         bgl::sampler(2, wgpu::ShaderStage::Fragment),
//     },
//     .label = "MaterialLayout"
// });
namespace bgl
{
// Uniform buffer binding.
// Uniforms are small, read-only, and frequently updated (camera, time, etc.).
// GPUs cache these aggressively (fastest buffer access in shaders).
// minBindingSize: minimum byte size guaranteed to the shader for this binding.
// Used for validation (prevents binding too-small ranges), including with
// dynamic offsets.
// hasDynamicOffset: allows passing a runtime offset when setting the bind
// group, which is useful for batching  multiple objects' uniforms in one buffer,
// then use dynamic offset to select which object's data to use.
inline wgpu::BindGroupLayoutEntry uniform(uint32_t binding,
	wgpu::ShaderStage visibility, uint64_t minBindingSize = 0,
	bool hasDynamicOffset = false)
{
	wgpu::BindGroupLayoutEntry entry{};

	entry.binding = binding;
	entry.visibility = visibility;
	entry.buffer.type = wgpu::BufferBindingType::Uniform;
	entry.buffer.hasDynamicOffset = hasDynamicOffset;
	entry.buffer.minBindingSize = minBindingSize;

	return entry;
}

// Storage buffer binding.
// Larger than uniforms, can be read-write (for compute shaders).
// Less aggressively cached, so prefer uniforms for small read-only data.
// readOnly: shader can only read. Enables GPU optimizations and allows
// the buffer to be bound to multiple shader stages simultaneously.
inline wgpu::BindGroupLayoutEntry storage(uint32_t binding,
	wgpu::ShaderStage visibility, uint64_t minBindingSize = 0,
	bool readOnly = false, bool hasDynamicOffset = false)
{
	wgpu::BindGroupLayoutEntry entry{};
	entry.binding = binding;
	entry.visibility = visibility;
	entry.buffer.type = readOnly
		? wgpu::BufferBindingType::ReadOnlyStorage
		: wgpu::BufferBindingType::Storage;
	entry.buffer.hasDynamicOffset = hasDynamicOffset;
	entry.buffer.minBindingSize = minBindingSize;

	return entry;
}

// Sampler binding.
// Samplers define *how* to read a texture: filtering, edge wrapping, etc.
// Separate from textures so you can mix-and-match (one texture, many samplers
// or many textures, one sampler).
// Types:
// - Filtering: interpolation enabled (most common)
// - NonFiltering: no interpolation (integer textures, exact pixel reads)
// - Comparison: returns 0/1 based on depth comparison (shadow mapping)
inline wgpu::BindGroupLayoutEntry sampler(
	uint32_t binding,
	wgpu::ShaderStage visibility,
	wgpu::SamplerBindingType type = wgpu::SamplerBindingType::Filtering)
{
	wgpu::BindGroupLayoutEntry entry{};
	entry.binding = binding;
	entry.visibility = visibility;
	entry.sampler.type = type;
	return entry;
}

// 2D texture binding (most common).
// sampleType: tells the GPU what format the shader expects:
// - Float: normalized colors (RGBA8, etc.), most textures
// - UnfilterableFloat: HDR formats that can't use linear filtering
// - Depth: depth textures (for shadow sampling, depth reads)
// - Sint/Uint: integer textures (IDs, indices, raw data)
inline wgpu::BindGroupLayoutEntry texture_2D(uint32_t binding,
	wgpu::ShaderStage visibility, wgpu::TextureSampleType sampleType,
	bool multisampled = false)
{
	wgpu::BindGroupLayoutEntry entry{};
	entry.binding = binding;
	entry.visibility = visibility;
	entry.texture.sampleType = sampleType;
	entry.texture.viewDimension = wgpu::TextureViewDimension::e2D;
	entry.texture.multisampled = multisampled;

	return entry;
}

// Cubemap texture (6 faces, for skyboxes, environment reflections).
inline wgpu::BindGroupLayoutEntry texture_cube(uint32_t binding,
	wgpu::ShaderStage visibility, wgpu::TextureSampleType sampleType)
{
	wgpu::BindGroupLayoutEntry entry{};
	entry.binding = binding;
	entry.visibility = visibility;
	entry.texture.sampleType = sampleType;
	entry.texture.viewDimension = wgpu::TextureViewDimension::Cube;
	entry.texture.multisampled = false;

	return entry;
}

// Storage texture (compute shaders that write directly to textures).
// Unlike sampled textures, these support direct pixel read/write access.
inline wgpu::BindGroupLayoutEntry storage_texture_2D(uint32_t binding,
	wgpu::ShaderStage visibility, wgpu::TextureFormat format,
	wgpu::StorageTextureAccess access = wgpu::StorageTextureAccess::WriteOnly)
{
	wgpu::BindGroupLayoutEntry entry{};
	entry.binding = binding;
	entry.visibility = visibility;
	entry.storageTexture.access = access;
	entry.storageTexture.format = format;
	entry.storageTexture.viewDimension = wgpu::TextureViewDimension::e2D;

	return entry;
}

} // namespace bgl

// Thin wrapper around wgpu::BindGroupLayout.
// Created via Device::createBindGroupLayout().
class BindGroupLayout
{
public:
	BindGroupLayout() = default;
	BindGroupLayout(wgpu::BindGroupLayout handle, std::string label);
	~BindGroupLayout();

	// Non-copyable (wraps GPU resource handle).
	BindGroupLayout(const BindGroupLayout& other) = delete;
	BindGroupLayout& operator=(const BindGroupLayout& other) = delete;

	// Moveable.
	BindGroupLayout(BindGroupLayout&& other) noexcept;
	BindGroupLayout& operator=(BindGroupLayout&& other) noexcept;

	explicit operator bool() const { return static_cast<bool>(layout_); }

	[[nodiscard]] wgpu::BindGroupLayout& handle() { return layout_; }
	[[nodiscard]] const wgpu::BindGroupLayout& handle() const { return layout_; }
	[[nodiscard]] const std::string& label() const { return label_; }

private:
	wgpu::BindGroupLayout layout_;
	std::string label_;
};

} // namespace renderer
