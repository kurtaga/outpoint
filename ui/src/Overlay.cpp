#include "ui/Overlay.hpp"

#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_wgpu.h>
#include <webgpu/webgpu_cpp.h>

#include "ui/detail/ImGuiContextLifetime.hpp"

namespace ui
{

Overlay::Overlay(const OverlayDescriptor& descriptor)
	: context_{ detail::create_imgui_context() },
	window_{ descriptor.window }, font_{ descriptor.font },
	currentTextureFormat_{ wgpu::TextureFormat::Undefined }
{
	makeCurrentContext();

	// Style is per-context, so set it here for every window's overlay.
	// Dark theme: white text, backgrounds matched to the scene clear color.
	ImGui::StyleColorsDark();

	const ImVec4 background{ 0x0c / 255.0f, 0x0c / 255.0f, 0x0d / 255.0f, 1.0f };

	ImVec4* colors = ImGui::GetStyle().Colors;
	colors[ImGuiCol_Text] = ImVec4{ 1.0f, 1.0f, 1.0f, 1.0f };
	colors[ImGuiCol_WindowBg] = background;
	colors[ImGuiCol_ChildBg] = background;
	colors[ImGuiCol_PopupBg] = background;
	colors[ImGuiCol_TitleBg] = background;
	colors[ImGuiCol_TitleBgActive] = background;
	colors[ImGuiCol_TitleBgCollapsed] = background;
	colors[ImGuiCol_MenuBarBg] = background;

	// NOTE: currently disabling persistent state, due to multi-window.
	ImGuiIO& io = ImGui::GetIO();
	io.IniFilename = nullptr;

	if (font_)
	{
		ImFontConfig config;
		config.FontDataOwnedByAtlas = false;
		io.Fonts->AddFontFromMemoryTTF(
			font_->data(),
			static_cast<int>(font_->size()),
			// TODO: understand this rasterization font size.
			// Probably should take DPI into account.
			16.0f,
			&config);
	}

	ImGui_ImplGlfw_InitForOther(window_, /*install_callbacks=*/false);
}

Overlay::~Overlay()
{
	makeCurrentContext();

	// Did Overlay::configure ran?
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

bool Overlay::isConfigured() const
{
	makeCurrentContext();

	return ImGui::GetIO().BackendRendererUserData != nullptr;
}

void Overlay::beginFrame(uint32_t targetWidth, uint32_t targetHeight) const
{
	makeCurrentContext();

	ImGui_ImplGlfw_NewFrame(); // gives mouse position, hover and focus

	// ImGui_ImplGlfw_NewFrame() just set DisplaySize by querying GLFW directly
	// for the live window size, bypassing our Window resize event. That event
	// is the ground truth for the whole frame and already sized the surface we
	// render into. So the two can disagree mid-frame. That is why we pass in
	// targetWidth and targetHeight and overwrite DisplaySize with them.

	// We divide by FramebufferScale (which the backend multiplies back in) so
	// the result lands exactly on the target pixels regardless of DPI. The
	// scale cancels.
	ImGuiIO& io = ImGui::GetIO();
	io.DisplaySize = ImVec2(
		static_cast<float>(targetWidth) / io.DisplayFramebufferScale.x,
		static_cast<float>(targetHeight) / io.DisplayFramebufferScale.y);

	// TODO: keyboard input wiring still not done.
	// Possibly make ui depend on platform module to reach into input codes
	// and make a new mapping?
	for (int button = 0; button < 3; button++)
	{
		io.AddMouseButtonEvent(button,
			glfwGetMouseButton(window_, button) == GLFW_PRESS);
	}

	// Start submitting draw commands until ImGui::EndFrame/ImGui::Render.
	ImGui::NewFrame();
}

void Overlay::endFrame() const
{
	makeCurrentContext();

	// Finalize draw data, so we can call ImGui::GetDrawData.
	ImGui::Render(); // calls ImGui::EndFrame internally
}

void Overlay::draw(const wgpu::RenderPassEncoder& passEncoder) const
{
	makeCurrentContext();

	ImGui_ImplWGPU_NewFrame();

	// Null until the main-world build half has produced a frame (e.g. before
	// the backend is configured). Nothing to submit then.
	ImDrawData* drawData = ImGui::GetDrawData();
	if (!drawData)
	{
		return;
	}

	// Submit the built UI's draw commands into the render pass encoder.
	ImGui_ImplWGPU_RenderDrawData(drawData, passEncoder.Get());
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