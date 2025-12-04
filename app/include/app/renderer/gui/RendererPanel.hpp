#pragma once

#include "renderer/GuiPanel.hpp"

namespace app
{
    struct RendererPanel : public renderer::GuiPanel
    {
        size_t& maxPointCount;
        float& basePointSize;
        float& clodFactor;

        explicit RendererPanel(size_t& maxPointCount_, float& basePointSize_, float& clodFactor_)
            : renderer::GuiPanel{ "Renderer" }, maxPointCount(maxPointCount_),
            basePointSize(basePointSize_), clodFactor(clodFactor_)
        {
        }

        void ui() override
        {
            ImGui::SeparatorText("Point clouds");
            //ImGui::Text("Point count: %0.1f million", float(pointCount) / 1'000'000.0f);
            size_t minVal = 1'000'000;
            size_t maxVal = 10'000'000;
            float temp = (float)maxPointCount / 1'000'000.0f;
            if (ImGui::SliderFloat("Point budget", &temp, 1.0f, 25.0f, "%.1f mil."))
                maxPointCount = (size_t)(temp * 1'000'000.0f);
            ImGui::SliderFloat("Point size", &basePointSize, 1.0f, 100.0f, "%.1f cm");
            ImGui::SliderFloat("Clod scaling", &clodFactor, 0.0f, 0.5f, "%.01f");
        }
    };
}