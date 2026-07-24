#pragma once

#include <webgpu/webgpu_cpp.h>

struct GLFWwindow;
struct ImGuiContext;

namespace ui
{

class Overlay
{
public:
	Overlay(GLFWwindow* window);

	~Overlay();

	void configure(const wgpu::Device& device,
		wgpu::TextureFormat textureFormat);

	void tick() const;

	void render(const wgpu::RenderPassEncoder& passEncoder) const;

	[[nodiscard]] bool wantsMouse() const;

	[[nodiscard]] bool wantsKeyboard() const;

private:
	void makeCurrentContext() const;

	ImGuiContext* context_;
	GLFWwindow* window_;
	wgpu::TextureFormat currentTextureFormat_;
};

} // namespace ui