#pragma once

#include <webgpu/webgpu_cpp.h>

struct GLFWwindow;

namespace renderer
{

class Device;

// Backend integration for Dear ImGui with GLFW and WebGPU.
// Handles initialization, shutdown, and frame lifecycle.
// Usage:
// ImGuiBackend imgui(window, device, swapchainFormat);
// // Each frame:
// imgui.beginFrame();
// ImGui::Begin("Window");
// // ... your ImGui code ...
// ImGui::End();
// imgui.endFrame();
// // Inside render pass (typically last pass):
// imgui.render(encoder);
class ImGuiBackend
{
public:
	ImGuiBackend(GLFWwindow* window, Device& device, wgpu::TextureFormat targetFormat);
	~ImGuiBackend();

	// Non-copyable (owns ImGui context).
	ImGuiBackend(const ImGuiBackend& other) = delete;
	ImGuiBackend& operator=(const ImGuiBackend& other) = delete;

	// Non-moveable (ImGui context is global state).
	ImGuiBackend(ImGuiBackend&& other) = delete;
	ImGuiBackend& operator=(ImGuiBackend&& other) = delete;

	// Start a new frame.
	// Call before any ImGui:: calls.
	void beginFrame();

	// End the frame and build draw data.
	// Call after all ImGui:: calls.
	void endFrame();

	// Render ImGui draw data to the given encoder.
	// Call inside a render pass that targets the swapchain.
	void render(wgpu::RenderPassEncoder encoder);

private:
	bool frameStarted_ = false;
};

} // namespace renderer
