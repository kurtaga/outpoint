#pragma once

#include <string>
#include <vector>
#include <deque>

#include "renderer/GuiPanel.hpp"

namespace app
{
    struct ThreadPoolPanel : public renderer::GuiPanel
    {
        core::ThreadPool& threadPool;
        std::deque<float> utilizationHistory;
        std::vector<std::deque<float>> threadActivity; // per-thread history

        static constexpr size_t kHistoryLength = 175;

        ThreadPoolPanel(core::ThreadPool& threadPool_)
            : GuiPanel{ "Thread Pool" }, threadPool(threadPool_)
        {
            utilizationHistory.resize(kHistoryLength, 0.0f);
        }

        void ui() override
        {
            const core::ThreadPoolSnapshot& snap = threadPool.snapshot();
            const size_t threadCount = snap.threads.size();

            if (threadActivity.size() != threadCount)
            {
                threadActivity.assign(threadCount, std::deque<float>(kHistoryLength, 0.0f));
            }

            // Track thread activity
            for (size_t i = 0; i < threadCount; ++i)
            {
                const bool working = snap.threads[i].isWorking;
                auto& hist = threadActivity[i];
                hist.pop_front();
                hist.push_back(working ? 1.0f : 0.0f);
            }

            // Summary
            ImGui::SeparatorText("Overview");
            ImGui::Text("Job queue: %zu", snap.pendingJobs);

            // Activity section
            ImGui::SeparatorText("Threads");

            const float labelWidth = 25.0f;
            const float graphHeight = 20.0f;
            const float spacing = 16.0f;

            for (size_t i = 0; i < threadCount; ++i)
            {
                float graphWidth = kHistoryLength;

                // Data prep
                std::vector<float> temp(threadActivity[i].begin(), threadActivity[i].end());
                const int window = 20;
                float recentActivity = 0.0f;
                if (temp.size() >= window)
                {
                    recentActivity = std::accumulate(temp.end() - window, temp.end(), 0.0f) / float(window);
                }

                // Color interpolation
                ImU32 lineColor = renderer::lerp_color(renderer::GuiColors::Background, renderer::GuiColors::Accent, recentActivity);

                ImGui::PushStyleColor(ImGuiCol_PlotLines, lineColor);

                // NOTE: you can disable ImGui alpha altering inside this function
                ImGui::BeginDisabled(true);

                // Plot full-width graph
                ImGui::PlotLines(
                    std::format("##thread_activity_{}", i).c_str(),
                    temp.data(),
                    static_cast<int>(temp.size()),
                    0,
                    nullptr,
                    0.0f,
                    1.0f,
                    ImVec2(graphWidth, graphHeight)
                );
                ImGui::EndDisabled();
                ImGui::PopStyleColor();
            }
        }
    };
}