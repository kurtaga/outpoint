#pragma once

#include <array>
#include <cstdint>

#include <glm/glm.hpp>

#include "graphics/Device.hpp"
#include "graphics/Viewport.hpp"
#include "graphics/Descriptors.hpp"
#include "engine/Type.hpp"

namespace engine
{

class Engine;

struct View
{
	glm::dvec3 position{ 0.0 };

	glm::mat3 rotationMatrix{ 1.0f }; // not a space-to-space transform
	glm::mat4 viewToClipMatrix{ 1.0f }; // projection matrix

	float nearPlane = 0.1f;
	float farPlane = 1000.0f;

	graphics::Viewport viewport;
};

// GPU uniform data for a view (std140 layout).
struct ViewGpu
{
	glm::mat4 worldToViewMatrix{ 1.0f }; // view matrix
	glm::mat4 viewToClipMatrix{ 1.0f }; // projection matrix
	glm::mat4 worldToClipMatrix{ 1.0f }; // view projection matrix
	glm::mat4 viewToWorldMatrix{ 1.0f }; // inverse view matrix
	glm::mat4 clipToViewMatrix{ 1.0f }; // inverse projection matrix
	glm::mat4 clipToWorldMatrix{ 1.0f }; // inverse view projection matrix

	glm::vec3 position{ 0.0f };
	float _pad0 = 0.0f;
	glm::vec3 forward{ 0.0f, 0.0f, -1.0f };
	float _pad1 = 0.0f;
	glm::vec3 up{ 0.0f, 1.0f, 0.0f };
	float _pad2 = 0.0f;

	float nearPlane = 0.1f;
	float farPlane = 10000.0f;
	float _pad3[2] = { 0.0f };

	uint32_t width = 1;
	uint32_t height = 1;
	float _pad4[2] = { 0.0f };

	// Focal length in pixels.
	glm::vec2 focalLength{ 0.0f };
	float _pad5[2] = { 0.0f };
};
static_assert(sizeof(ViewGpu) % 16 == 0);

struct ViewBindGroup
{
	static inline const graphics::BindGroupLayoutDescriptor LAYOUT = {
		.label = type::label<ViewBindGroup>(),
		.entries = {
			wgpu::BindGroupLayoutEntry{
				.binding = 0,
				.visibility = wgpu::ShaderStage::Vertex |
					wgpu::ShaderStage::Fragment | wgpu::ShaderStage::Compute,
				.buffer = wgpu::BufferBindingLayout{
					.type = wgpu::BufferBindingType::Uniform,
					.hasDynamicOffset = false,
					.minBindingSize = sizeof(ViewGpu),
				}
			}
		}
	};

	wgpu::BindGroup bindGroup;

	operator wgpu::BindGroup() const { return bindGroup; }
};

struct ViewDepthTarget
{
	static constexpr wgpu::TextureFormat FORMAT =
		wgpu::TextureFormat::Depth32Float;

	wgpu::Texture texture;
	wgpu::TextureView view;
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

	std::array<wgpu::Texture, 2> textures;
	std::array<wgpu::TextureView, 2> views;
	uint8_t currentIndex = 0;

	// NOTE: only interact with bottom two methods from outside.
	// TODO: in reality this should be be a class so the invariant
	// (currentIndex either 0 or 1) cannot be corrupted from outside.
	wgpu::TextureView& current() { return views[currentIndex]; }

	PingPong pingPong()
	{
		wgpu::TextureView& source = views[currentIndex];

		currentIndex ^= 1;

		return PingPong{ source, views[currentIndex] };

	}
};

struct ViewPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine