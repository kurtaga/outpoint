#include "renderer/ImGuiBackend.hpp"

#include <stdexcept>

#include <imgui/imgui.h>
#include <imgui/imgui_impl_glfw.h>
#include <imgui/imgui_impl_wgpu.h>

#include "renderer/Device.hpp"

namespace renderer
{

ImGuiBackend::ImGuiBackend(GLFWwindow* window, Device& device,
	wgpu::TextureFormat targetFormat)
{
	IMGUI_CHECKVERSION();
	ImGui::CreateContext();

	ImGuiIO& io = ImGui::GetIO();
	io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
	io.IniFilename = nullptr; // no init file saved

	ImGui::StyleColorsDark();

	if (!ImGui_ImplGlfw_InitForOther(window, true))
	{
		ImGui::DestroyContext();
		throw std::runtime_error("Failed to initialize ImGui GLFW backend");
	}

	ImGui_ImplWGPU_InitInfo initInfo{};
	initInfo.Device = device.handle().Get();
	initInfo.NumFramesInFlight = 3;
	initInfo.RenderTargetFormat = static_cast<WGPUTextureFormat>(targetFormat);
	initInfo.DepthStencilFormat = WGPUTextureFormat_Undefined;

	if (!ImGui_ImplWGPU_Init(&initInfo))
	{
		ImGui_ImplGlfw_Shutdown();
		ImGui::DestroyContext();
		throw std::runtime_error("Failed to initialize ImGui WebGPU backend");
	}
}

ImGuiBackend::~ImGuiBackend()
{
	ImGui_ImplWGPU_Shutdown();
	ImGui_ImplGlfw_Shutdown();
	ImGui::DestroyContext();
}

void ImGuiBackend::beginFrame()
{
	if (frameStarted_)
	{
		throw std::runtime_error("ImGuiBackend::beginFrame() called twice without endFrame()");
	}

	ImGui_ImplWGPU_NewFrame();
	ImGui_ImplGlfw_NewFrame();
	ImGui::NewFrame();

	frameStarted_ = true;
}

void ImGuiBackend::endFrame()
{
	if (!frameStarted_)
	{
		throw std::runtime_error("ImGuiBackend::endFrame() called without beginFrame()");
	}

	ImGui::Render();
	frameStarted_ = false;
}

void ImGuiBackend::render(wgpu::RenderPassEncoder encoder)
{
	ImDrawData* drawData = ImGui::GetDrawData();
	if (drawData)
	{
		ImGui_ImplWGPU_RenderDrawData(drawData, encoder.Get());
	}
}

} // namespace renderer
