#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{

struct SamplerDesc
{
	// Address modes is what happens at texture edges.
	wgpu::AddressMode addressU = wgpu::AddressMode::ClampToEdge;
	wgpu::AddressMode addressV = wgpu::AddressMode::ClampToEdge;
	wgpu::AddressMode addressW = wgpu::AddressMode::ClampToEdge;

	// Filtering
	// When the texture is minified.
	wgpu::FilterMode minFilter = wgpu::FilterMode::Linear;
	// When the texture is magnified.
	wgpu::FilterMode magFilter = wgpu::FilterMode::Linear;
	// How the GPU blends between mip levels.
	wgpu::MipmapFilterMode mipmapFilter = wgpu::MipmapFilterMode::Linear;

	// Clamp mip levels range. 
	// These limits are only relevant when the texture has mipmaps.
	float lodMinClamp = 0.0f;
	float lodMaxClamp = 32.0f; // no effective clamping (large default)

	// Comparison function only for depth/shadow sampling.
	// Should be undefined for everything else.
	wgpu::CompareFunction compare = wgpu::CompareFunction::Undefined;

	// Anisotropic filtering improves quality at oblique angles, when one pixel covers long distances.
	// Rule of thumb is to enable it for terrain/floors/walls.
	uint16_t maxAnisotropy = 1;

	std::string_view label = {};
};

// Common sampler presets.
namespace sampler
{

inline SamplerDesc linear_clamp()
{
	return SamplerDesc{
		.addressU = wgpu::AddressMode::ClampToEdge,
		.addressV = wgpu::AddressMode::ClampToEdge,
		.minFilter = wgpu::FilterMode::Linear,
		.magFilter = wgpu::FilterMode::Linear,
		.mipmapFilter = wgpu::MipmapFilterMode::Linear,
	};
}

// Typical tiling material sampler (brick/floor).
inline SamplerDesc linear_repeat()
{
	return SamplerDesc{
		.addressU = wgpu::AddressMode::Repeat,
		.addressV = wgpu::AddressMode::Repeat,
		.minFilter = wgpu::FilterMode::Linear,
		.magFilter = wgpu::FilterMode::Linear,
		.mipmapFilter = wgpu::MipmapFilterMode::Linear,
	};
}

// Pixel-art, nearest-neighbor lookup sampler for non-tiling textures.
// No interpolation between texels or mip levels (blocky and sharp).
inline SamplerDesc nearest_clamp()
{
	return SamplerDesc{
		.addressU = wgpu::AddressMode::ClampToEdge,
		.addressV = wgpu::AddressMode::ClampToEdge,
		.minFilter = wgpu::FilterMode::Nearest,
		.magFilter = wgpu::FilterMode::Nearest,
		.mipmapFilter = wgpu::MipmapFilterMode::Nearest,
	};
}

inline SamplerDesc nereast_repeat()
{
	return SamplerDesc{
		.addressU = wgpu::AddressMode::Repeat,
		.addressV = wgpu::AddressMode::Repeat,
		.minFilter = wgpu::FilterMode::Nearest,
		.magFilter = wgpu::FilterMode::Nearest,
		.mipmapFilter = wgpu::MipmapFilterMode::Nearest,
	};
}

// With compare enabled, the "sample" result is not the raw depth value.
// Instead it returns the comparison outcome against a reference depth.
inline SamplerDesc shadow_compare_less()
{
	return SamplerDesc{
		.addressU = wgpu::AddressMode::ClampToEdge,
		.addressV = wgpu::AddressMode::ClampToEdge,
		.minFilter = wgpu::FilterMode::Linear,
		.magFilter = wgpu::FilterMode::Linear,
		.compare = wgpu::CompareFunction::Less,
	};
}

} // namespace renderer::samplers

// Thin wrapper around wgpu::Sampler.
// Created by Device::createSampler(), not directly.
class Sampler
{
public:
	Sampler() = default;
	Sampler(wgpu::Sampler handle, const SamplerDesc& desc);
	~Sampler();

	// Non-copyable.
	Sampler(const Sampler& other) = delete;
	Sampler& operator=(const Sampler& other) = delete;

	// Moveable.
	Sampler(Sampler&& other) noexcept;
	Sampler& operator=(Sampler&& other) noexcept;

	explicit operator bool() const { return static_cast<bool>(sampler_); }

	// Getters
	[[nodiscard]] wgpu::Sampler& handle() { return sampler_; }
	[[nodiscard]] const wgpu::Sampler& handle() const { return sampler_; }
	[[nodiscard]] const std::string& label() const { return label_; }

private:
	wgpu::Sampler sampler_;

	std::string label_;
};

} // namespace renderer
