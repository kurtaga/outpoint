#pragma once

#include <deque>

#include "renderer/GuiPanel.hpp"
#include "core/Timer.hpp"

namespace app
{
    struct PerformancePanel : public renderer::GuiPanel
    {
        core::Timer& timer;
        size_t samples;
        std::deque<float> fpsHistory;

        PerformancePanel(core::Timer& timer_, float samples_ = 180)
            : GuiPanel{ "Performance" }, timer(timer_), samples(samples_)
        {
            fpsHistory.resize(samples, 0.0f);
        }

        void ui() override
        {
            float fps = timer.fps(1.0f);

            // Shift history and push new sample
            fpsHistory.pop_front();
            fpsHistory.push_back(fps);

            ImGui::SeparatorText("Fps");

            // Compute basic stats
            float minFps = *std::min_element(fpsHistory.begin(), fpsHistory.end());
            float maxFps = *std::max_element(fpsHistory.begin(), fpsHistory.end());

            ImGui::Text("Fps: %.2f", fps);

            ImGui::PushStyleColor(ImGuiCol_PlotLines, renderer::GuiColors::Background);
            ImGui::BeginDisabled(true);
            // std::deque is not contiguous in memory, thus we need to copy
            // to contigious
            std::vector<float> temp(fpsHistory.begin(), fpsHistory.end());
            ImGui::PlotLines(
                "##fps_graph", // label - ## hides the label from gui
                temp.data(), // values
                static_cast<int>(temp.size()), // values count
                0, // values offset
                nullptr, // overlay text
                0.0f, // scale min
                maxFps * 1.2f, // scale max
                ImVec2(100, 40), // graph size
                sizeof(float) // unnecessary, stride between values
            );

            ImGui::EndDisabled();
            ImGui::PopStyleColor();
        }
    };
}