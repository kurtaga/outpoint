#include "ui/Overlay.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_wgpu.h>
#include <webgpu/webgpu_cpp.h>

#include "ui/detail/ImGuiContextLifetime.hpp"

namespace ui
{

Overlay::Overlay(GLFWwindow* window)
	: context_{ detail::create_imgui_context() }
	, window_{ window }
{
	makeCurrentContext();

	ImGui_ImplGlfw_InitForOther(window_, /*install_callbacks=*/false);
}

Overlay::~Overlay()
{
	makeCurrentContext();

	// Overlay::configure ran?
	if (ImGui::GetIO().BackendRendererUserData != nullptr)
	{
		ImGui_ImplWGPU_Shutdown();
	}

	ImGui_ImplGlfw_Shutdown();

	detail::destroy_imgui_context(context_);
}

void Overlay::configure(const wgpu::Device& device,
	wgpu::TextureFormat textureFormat)
{
	makeCurrentContext();

	if (ImGui::GetIO().BackendRendererUserData &&
		textureFormat == currentTextureFormat_)
	{
		return; // unchanged, do nothing
	}

	if (ImGui::GetIO().BackendRendererUserData)
	{
		ImGui_ImplWGPU_Shutdown(); // format changed, so re-init
	}

	ImGui_ImplWGPU_InitInfo info{};
	info.Device = device.Get();
	info.NumFramesInFlight = 3; // TODO: research.
	info.RenderTargetFormat = static_cast<WGPUTextureFormat>(textureFormat);
	// ImGui doesn't use depth attachment. It is only here in case
	// we decided to draw UI in the same pass as the 3D scene, where
	// it would already be declared.
	info.DepthStencilFormat = WGPUTextureFormat_Undefined;

	ImGui_ImplWGPU_Init(&info);

	currentTextureFormat_ = textureFormat;
}

void Overlay::tick() const
{
	makeCurrentContext();

	ImGui_ImplWGPU_NewFrame();
	ImGui_ImplGlfw_NewFrame(); // gives mouse position / hover / focus

	// TODO: keyboard input wiring still not done.
	// Possibly make ui depend on platform module to reach into input codes
	// and make a new mapping?
	ImGuiIO& io = ImGui::GetIO();
	for (int button = 0; button < 3; button++)
	{
		io.AddMouseButtonEvent(button,
			glfwGetMouseButton(window_, button) == GLFW_PRESS);
	}

	// Start submitting draw commands until ImGui::EndFrame/ImGui::Render.
	ImGui::NewFrame();
}

void Overlay::render(const wgpu::RenderPassEncoder& passEncoder) const
{
	makeCurrentContext();

	// Finalize draw data, so we can call ImGui::GetDrawData.
	ImGui::Render(); // calls ImGui::EndFrame internally

	ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), passEncoder.Get());
}

bool Overlay::wantsMouse() const
{
	makeCurrentContext();
	
	return ImGui::GetIO().WantCaptureMouse;
}

bool Overlay::wantsKeyboard() const
{
	makeCurrentContext();

	return ImGui::GetIO().WantCaptureKeyboard;
}

void Overlay::makeCurrentContext() const
{
	ImGui::SetCurrentContext(context_);
}

} // namespace ui