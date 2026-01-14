#pragma once
#include <string>
#include <vector>
#include <functional>

#include "renderer/graph/Pass.hpp"
#include "renderer/gui/ImGuiContext.hpp"
#include "renderer/gui/GuiPanel.hpp"
#include "renderer/RenderTarget.hpp"

namespace renderer
{
    class GuiPass : public renderer::Pass
    {
    public:
        GuiPass(std::string name, renderer::ImGuiContext& imGui)
            : Pass(std::move(name)), imGui_(imGui)
        {
        }

        void addPanel(std::unique_ptr<GuiPanel> panel)
        {
            panels_.push_back(std::move(panel));
        }

        void execute(wgpu::CommandEncoder commandEncoder, const RenderSubmission& submission,
            RenderTarget& renderTarget, Device& device, Allocator& allocator) override
        {
            imGui_.begin(); // setup new ImGui frame

            // Early out if no panels
            if (panels_.empty())
            {   
                imGui_.end(); // cleans up ImGui per-frame state (optional)
                return;
            }

            // Build ImGui command list
            // Each panel pushes ImGui commands into ImGui's internal
            // command buffer on the Cpu
            for (auto& panel : panels_)
            {
                panel->draw();
            }

            // Converts all recorded ImGui commands into Gpu draw calls
            ImGui::Render();

            // Early out if there is nothing to draw
            const ImDrawData* drawData = ImGui::GetDrawData();
            if (!drawData || drawData->TotalVtxCount == 0)
            {
				imGui_.end();
                return;
            }

            // TODO: this should not be hardcoded, but in
            // implement() in GuiPassBuilder (encoder.attachColor() or similiar)
            // which sets a callback of GuiPass.
           
            // Draw ImGui directly onto the current render target
            wgpu::RenderPassColorAttachment color{};
            color.view = renderTarget.colorTextures()[0].view();
            color.loadOp = wgpu::LoadOp::Load;
            color.storeOp = wgpu::StoreOp::Store;

            wgpu::RenderPassDescriptor desc{};
            desc.colorAttachmentCount = 1;
            desc.colorAttachments = &color;

            wgpu::RenderPassEncoder pass = commandEncoder.BeginRenderPass(&desc);

            // Actually uploads buffers and issues Gpu draw calls
            imGui_.render(pass);
            
            pass.End();

            imGui_.end();
        }

    private:
        renderer::ImGuiContext& imGui_;

        std::vector<std::unique_ptr<GuiPanel>> panels_;
    };
}
