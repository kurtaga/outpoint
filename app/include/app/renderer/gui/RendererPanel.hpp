#pragma once

#include "renderer/GuiPanel.hpp"

namespace app
{
    struct RendererPanel : public renderer::GuiPanel
    {
        float& basePointSize;
        float& clodFactor;

        explicit RendererPanel(float& basePointSize_, float& clodFactor_)
            : renderer::GuiPanel{ "Settings" }, basePointSize(basePointSize_), clodFactor(clodFactor_)
        {
        }

        void ui() override
        {
            ImGui::SeparatorText("Rendering");
            ImGui::SliderFloat("Point size", &basePointSize, 1.0f, 100.0f, "%.1f");
            ImGui::SliderFloat("Clod", &clodFactor, 0.0f, 0.5f, "%.01f");
        }
    };
}