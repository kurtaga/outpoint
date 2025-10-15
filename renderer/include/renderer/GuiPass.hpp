#pragma once
#include <string>
#include <vector>
#include <functional>

#include "renderer/Pass.hpp"
#include "renderer/ImGuiContext.hpp"
#include "renderer/GuiPanel.hpp"
#include "renderer/RenderTarget.hpp"

namespace renderer
{
    class GuiPass : public renderer::Pass
    {
    public:
        GuiPass(std::string name, renderer::ImGuiContext& context)
            : Pass(std::move(name)), context_(context)
        {
        }

        void addPanel(std::unique_ptr<GuiPanel> panel)
        {
            panels_.push_back(std::move(panel));
        }

        void execute(wgpu::CommandEncoder commandEncoder, FrameInput& frameInput,
            RenderTarget& renderTarget, Device& device, Allocator& allocator) override
        {
            if (panels_.empty())
            {
                return;
            }

            // Build all panels
            for (auto& panel : panels_)
            {
                panel->draw();
            }

            ImGui::Render();
            const ImDrawData* drawData = ImGui::GetDrawData();
            if (!drawData || drawData->TotalVtxCount == 0)
            {
                return;
            }

            wgpu::RenderPassColorAttachment color{};
            color.view = renderTarget.colorTextures()[0].view();
            color.loadOp = wgpu::LoadOp::Load;
            color.storeOp = wgpu::StoreOp::Store;

            wgpu::RenderPassDescriptor desc{};
            desc.colorAttachmentCount = 1;
            desc.colorAttachments = &color;

            wgpu::RenderPassEncoder pass = commandEncoder.BeginRenderPass(&desc);

            context_.render(pass);
            
            pass.End();
        }

    private:
        renderer::ImGuiContext& context_;

        std::vector<std::unique_ptr<GuiPanel>> panels_;
    };
}
