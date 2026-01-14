#pragma once

#include <webgpu/webgpu_cpp.h>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define NOGDI
#include "imgui/imgui.h"
#include "imgui/imgui_impl_glfw.h"
#include "imgui/imgui_impl_wgpu.h"

#include "renderer/Device.hpp"

struct GLFWwindow; // Forward declare, no GLFW include

namespace renderer
{
    class ImGuiContext
    {
    public:
        ImGuiContext(GLFWwindow* glfwWindow, renderer::Device& device,
            wgpu::TextureFormat swapchainFormat)
            : device_(device)
        {
            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
            ImGui::StyleColorsDark();

            ImGui_ImplGlfw_InitForOther(glfwWindow, true);

            WGPUDevice wgpuDevice = device_.handle().Get();

            ImGui_ImplWGPU_InitInfo init_info = {};
            init_info.Device = wgpuDevice;
            init_info.NumFramesInFlight = 3;
            init_info.RenderTargetFormat = static_cast<WGPUTextureFormat>(swapchainFormat);
            init_info.DepthStencilFormat = WGPUTextureFormat_Undefined;

            ImGui_ImplWGPU_Init(&init_info);
        }

        ~ImGuiContext()
        {
            ImGui_ImplWGPU_Shutdown();
            ImGui_ImplGlfw_Shutdown();
            ImGui::DestroyContext();
        }

        // Start recording ImGui commands for this new frame
        void begin()
        {
            ImGui_ImplWGPU_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();
        }

        void render(wgpu::RenderPassEncoder encoder)
        {
            ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), encoder.Get());
        }

        // Cleans up
        void end()
        {
            ImGui::EndFrame(); // just wraps up per-frame state
        }

    private:
        renderer::Device& device_;
    };
}
