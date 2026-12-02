#pragma once

#include <array>
#include <cstdint>

#include <glm/glm.hpp>

#include "math/Color.hpp"
#include "math/Rectangle.hpp"
#include "graphics/Device.hpp"
#include "graphics/Descriptors.hpp"
#include "graphics/TextureCache.hpp"
#include "engine/Type.hpp"
#include "engine/HighLowVec3Gpu.hpp"

namespace engine
{

class Engine;

struct View
{
	glm::dvec3 position{ 0.0 };

	glm::mat3 viewRotationToWorld{ 1.0f }; // not a space-to-space transform
	glm::mat4 viewToClip{ 1.0f }; // projection matrix

	float nearPlane = 0.1f;

	math::Rectangle<uint32_t> pixelViewport;

	math::Color clearColor{};
};

// GPU uniform data for a view (std140 layout).
struct alignas(16) ViewGpu
{
	HighLowVec3Gpu translation;

	// NOTE: glm::mat3's columns are 12-byte,
	// but WGSL pads every vec3 to 16 bytes.
	// glm::mat4's columns are already 16-byte, so we use it instead,
	// and leave its translation column unused (translation encoded above).
	glm::mat4 worldToViewLinear{ 1.0f }; // rotation only view matrix
	glm::mat4 viewToClip{ 1.0f }; // projection matrix

	glm::vec3 forward{ 0.0f, 0.0f, -1.0f };
	float _pad2 = 0.0f;
	glm::vec3 up{ 0.0f, 1.0f, 0.0f };
	float _pad3 = 0.0f;

	float nearPlane = 0.1f;
	float farPlane = 0.0f; // TODO: fix this (now using infinite far plane)
	float _pad4[2] = { 0.0f };

	std::uint32_t width = 1;
	std::uint32_t height = 1;
	float _pad5[2] = { 0.0f };

	glm::vec2 focalLengthPixels{ 0.0f };
	float _pad6[2] = { 0.0f };
};
static_assert(sizeof(ViewGpu) % 16 == 0);

struct ViewBindGroupEntry
{
	static constexpr wgpu::BindGroupLayoutEntry LAYOUT =
		graphics::layout_entry::uniform(0, wgpu::ShaderStage::Vertex |
			wgpu::ShaderStage::Fragment | wgpu::ShaderStage::Compute,
			sizeof(ViewGpu));

	wgpu::BindGroupEntry bindGroupEntry;

	operator wgpu::BindGroupEntry() const { return bindGroupEntry; }
};

// TODO: possibly leave this as default view bind group.
// struct ViewBindGroup {
//		static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
// 			.label = "view",
// 			.entries = {
// 				ViewBindGroupEntry::LAYOUT
// 			},
//		}
// };
//
// 	wgpu::BindGroup bindGroup;
// 	operator wgpu::BindGroup() const { return bindGroup; }
// };

struct ViewDepthTarget
{
	static constexpr wgpu::TextureFormat FORMAT =
		wgpu::TextureFormat::Depth32Float;

	// Use this as reversed-Z depth.
	static constexpr wgpu::CompareFunction COMPARE =
		wgpu::CompareFunction::Greater;
	static constexpr float CLEAR_VALUE = 0.0f;

	graphics::CachedTexture cachedTexture;
	bool shouldClear = true;

	wgpu::RenderPassDepthStencilAttachment depthAttachment()
	{
		const bool clear = shouldClear;
		shouldClear = false;

		return wgpu::RenderPassDepthStencilAttachment{
			.view = cachedTexture.view,
			.depthLoadOp = clear ? wgpu::LoadOp::Clear : wgpu::LoadOp::Load,
			.depthStoreOp = wgpu::StoreOp::Store,
			.depthClearValue = CLEAR_VALUE,
		};
	}
};

struct PingPong
{
	wgpu::TextureView& source;
	wgpu::TextureView& destination;
};

struct ViewColorTargets
{
	static constexpr wgpu::TextureFormat FORMAT =
		wgpu::TextureFormat::RGBA8Unorm;

	math::Color clearColor{};
	bool shouldClear = true;

	std::array<graphics::CachedTexture, 2> cachedTextures;
	bool currentIndex = 0; // 1 bit (0 or 1)

	// NOTE: only interact with bottom methods from outside.
	// TODO: in reality this should be be a class so the invariant
	// (currentIndex either 0 or 1) cannot be corrupted from outside.
	const graphics::CachedTexture& current() const
	{
		return cachedTextures[currentIndex];
	}

	wgpu::RenderPassColorAttachment colorAttachment()
	{
		const bool clear = shouldClear;
		shouldClear = false;

		return wgpu::RenderPassColorAttachment{
			.view = current().view,
			.loadOp = clear ? wgpu::LoadOp::Clear : wgpu::LoadOp::Load,
			.storeOp = wgpu::StoreOp::Store,
			.clearValue = { clearColor.r, clearColor.g,
				clearColor.b, clearColor.a },
		};
	}

	PingPong pingPong()
	{
		wgpu::TextureView& source = cachedTextures[currentIndex].view;

		currentIndex ^= 1;

		return PingPong{ source, cachedTextures[currentIndex].view };
	}
};

struct ViewPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine