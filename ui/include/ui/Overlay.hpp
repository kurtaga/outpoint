#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "core/Assets.hpp"

struct GLFWwindow;
struct ImGuiContext;

namespace ui
{

struct OverlayDescriptor
{
	GLFWwindow* window;
	core::Asset<std::vector<std::byte>> font = {};
};

class Overlay
{
public:
	Overlay(const OverlayDescriptor &descriptor);

	~Overlay();

	void configure(const wgpu::Device& device,
		wgpu::TextureFormat textureFormat);

	// True once configure has initialized the WGPU backend. The main-world
	// build must wait for this, as it happens render-side.
	[[nodiscard]] bool isConfigured() const;

	void beginFrame(uint32_t targetWidth, uint32_t targetHeight) const;

	void endFrame() const;

	void draw(const wgpu::RenderPassEncoder& passEncoder) const;

	[[nodiscard]] bool wantsMouse() const;

	[[nodiscard]] bool wantsKeyboard() const;

	// Make this overlay's ImGui context the current one. Each overlay owns its
	// own context, so anything issuing ImGui commands for a specific window
	// (e.g. a panel building between beginFrame and endFrame) must call this
	// first.
	void makeCurrentContext() const;

private:
	ImGuiContext* context_;
	GLFWwindow* window_;
	core::Asset<std::vector<std::byte>> font_;
	wgpu::TextureFormat currentTextureFormat_;
};

} // namespace ui