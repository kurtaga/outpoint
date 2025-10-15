#pragma once

#include <webgpu/webgpu_cpp.h>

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

        // Begin a new ImGui frame
        void beginFrame()
        {
            ImGui_ImplWGPU_NewFrame();
            ImGui_ImplGlfw_NewFrame();
            ImGui::NewFrame();
        }

        // End the frame (call before submitting render graph)
        void endFrame()
        {
            ImGui::Render();

            const ImDrawData* drawData = ImGui::GetDrawData();
            if (!drawData || drawData->TotalVtxCount == 0)
                printf("[ImGui] No draw data!\n");
        }


        // Record ImGui draw calls into your active render pass
        void render(wgpu::RenderPassEncoder encoder)
        {
            ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(), encoder.Get());
        }

    private:
        renderer::Device& device_;
    };
}
