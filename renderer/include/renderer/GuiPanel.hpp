#pragma once

#include <string>
#include <format>
#include <numeric>

#include "imgui/imgui.h"

#include "core/Timer.hpp"
#include "core/ThreadPool.hpp"
#include "renderer/VramHeap.hpp"

namespace renderer
{
    struct GuiColors
    {
        static constexpr ImU32 White = IM_COL32(230, 230, 230, 255);
        static constexpr ImU32 Black = IM_COL32(21, 21, 21, 255);
        static constexpr ImU32 Background = IM_COL32(155, 155, 155, 255);
        static constexpr ImU32 Accent = IM_COL32(71, 138, 201, 255);
    };

    inline ImU32 lerp_color(ImU32 c1, ImU32 c2, float t)
    {
        ImVec4 col1 = ImGui::ColorConvertU32ToFloat4(c1);
        ImVec4 col2 = ImGui::ColorConvertU32ToFloat4(c2);
        ImVec4 out = ImVec4(
            col1.x + (col2.x - col1.x) * t,
            col1.y + (col2.y - col1.y) * t,
            col1.z + (col2.z - col1.z) * t,
            col1.w + (col2.w - col1.w) * t
        );
        return ImGui::ColorConvertFloat4ToU32(out);
    }

    struct GuiPanel
    {
        std::string title;
        bool visible = true;
        ImGuiWindowFlags flags =
            ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse;

        // Pass by value + move is considered the modern pattern
        // If we pass an rvalue, we just move it once - no copy.
        // If we pass an lvalue, it gets copied into constructor, but
        // then we move it, so the original one stays.
        // Also we put explicit to prevent accidental implicit conversion
        // on constructors with single arguments.
        // Without explicit "GuiPanel panel = "Performance";" would compile.
        explicit GuiPanel(std::string title_)
            : title(std::move(title_))
        {
        }

        GuiPanel(std::string title_, ImGuiWindowFlags flags_)
            : title(std::move(title_)), flags(flags_)
        {
        }

        virtual ~GuiPanel() = default;

        void draw()
        {
            if (!visible)
            {
                return;
            }

            if (ImGui::Begin(title.c_str(), &visible, flags))
            {
                ui();
            }

            ImGui::End();
        }

    protected:
        virtual void ui() = 0;
    };


    struct PerformancePanel : public GuiPanel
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

            ImGui::PushStyleColor(ImGuiCol_PlotLines, GuiColors::Background);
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

    struct VramPanel : public GuiPanel
    {
        renderer::VramHeap& vramHeap;

        explicit VramPanel(renderer::VramHeap& vramHeap_)
            : GuiPanel{ "Vram" }, vramHeap(vramHeap_) {
        }

        void ui() override
        {
            const VramHeapSnapshot heapSnap = vramHeap.snapshot();

            // Style setup
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6, 4));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8, 4));

            // Header
            ImGui::SeparatorText("Overview");

            ImGui::Columns(2, nullptr, false);
            ImGui::SetColumnWidth(0, 120.0f);

            ImGui::Text("Capacity:"); ImGui::NextColumn();
            ImGui::Text("%.1f MiB", core::to_MiB(heapSnap.maxHeapSize));
            ImGui::NextColumn();

            ImGui::Text("Min. page size:"); ImGui::NextColumn();
            ImGui::Text("%.1f MiB", core::to_MiB(heapSnap.minPageSize));
            ImGui::NextColumn();

            float capacityRatio = (float) heapSnap.totalBytes / (float) heapSnap.maxHeapSize;
            ImGui::Text("Allocated:"); ImGui::NextColumn();
            ImGui::Text("%.1f %% (%.1f / %.1f MiB)",
                capacityRatio * 100.f,
                core::to_MiB(heapSnap.totalBytes),
                core::to_MiB(heapSnap.maxHeapSize));
            ImGui::NextColumn();

            ImGui::Text("Utilization:"); ImGui::NextColumn();
            ImGui::Text("%.1f %% (%.1f / %.1f MiB)",
                heapSnap.utilization * 100, core::to_MiB(heapSnap.usedBytes),
                core::to_MiB(heapSnap.totalBytes));
            ImGui::NextColumn();

            ImGui::Columns(1);

            ImGui::SeparatorText("Pools");

            // Pools
            for (const VramPoolSnapshot& poolSnap : heapSnap.pools)
            {
                std::string label = std::format("{} ({}, {:.1f}%)",
                    to_string(poolSnap.usage),
                    static_cast<uint64_t>(poolSnap.numberOfPages),
                    poolSnap.utilization * 100.0f);

                if (ImGui::TreeNodeEx(label.c_str(), ImGuiTreeNodeFlags_DefaultOpen))
                {
                    ImGui::SeparatorText("General");

                    ImGui::Columns(2, nullptr, false);
                    ImGui::SetColumnWidth(0, 120.0f);
                    ImGui::Text("Utilization:"); ImGui::NextColumn();
                    ImGui::Text("%.1f %% (%.1f / %.1f MiB)", poolSnap.utilization * 100,
                        core::to_MiB(poolSnap.usedBytes), core::to_MiB(poolSnap.totalBytes));
                    ImGui::NextColumn();
                    ImGui::Text("Avg. frag.:"); ImGui::NextColumn();
                    ImGui::Text("%.1f %%", poolSnap.avgFragmentation * 100);
                    ImGui::NextColumn();

                    ImGui::Text("Max. frag.:"); ImGui::NextColumn();
                    ImGui::Text("%.1f %%", poolSnap.maxFragmentation * 100);
                    ImGui::NextColumn();

                    ImGui::Columns(1);

                    ImGui::SeparatorText("Pages");

                    // Pages
                    for (size_t i = 0; i < poolSnap.pages.size(); i++)
                    {
                        const VramPageSnapshot& pageSnap = poolSnap.pages[i];

                        // Get low-level command list
                        ImDrawList* dl = ImGui::GetWindowDrawList(); 

                        // Returns absolute screen coordinates in pixels,
                        // where next ImGui item will be place
                        ImVec2 position = ImGui::GetCursorScreenPos(); 

                        float width = 375.0f;
                        float height = 18.0f;

                        ImVec2 pagePos = ImGui::GetCursorScreenPos();
                        ImVec2 pageSize(width, height);

                        ImVec2 freePos = ImGui::GetCursorScreenPos();
                        // Draw page background (as all used)
                        dl->AddRectFilled(
                            pagePos,
                            ImVec2(pagePos.x + width, pagePos.y + height),
                            GuiColors::Accent);

                        for (const VramRange& range : pageSnap.freeRanges)
                        {
                            float x1 = freePos.x + (float)range.offset / (float)pageSnap.totalBytes * width;
                            float x2 = freePos.x + (float)(range.offset + range.size) / (float)pageSnap.totalBytes * width;
                            ImVec2 p1(x1, freePos.y);
                            ImVec2 p2(x2, freePos.y + height);

                            // Draw free range
                            dl->AddRectFilled(p1, p2, GuiColors::Background); 
                        }

                        // Add invisible button for hover
                        ImGui::SetCursorScreenPos(pagePos);
                        ImGui::InvisibleButton(std::format("page_hover_{}", pageSnap.pageIndex).c_str(), pageSize);// unique per page

                        if (ImGui::IsItemHovered())
                        {
                            ImGui::BeginTooltip();
                            ImGui::Text("Free: %.1f KiB", core::to_KiB(pageSnap.totalBytes - pageSnap.usedBytes));
                            ImGui::Text("Largest free block: %.1f KiB", core::to_KiB(pageSnap.largestFreeRange));
                            ImGui::Text("Fragmentation: %.1f%%", pageSnap.fragmentation);
                            ImGui::EndTooltip();
                        }

                        float sizeMiB = core::to_MiB(pageSnap.totalBytes);
                        std::string label = std::format("{:.1f} MiB", sizeMiB);

                        // Draw text *inside* the bar, slightly inset
                        dl->AddText(
                            ImVec2(pagePos.x + 6.0f, pagePos.y + 2.0f),
                            IM_COL32(255, 255, 255, 255),
                            label.c_str()
                        );

                        ImGui::Dummy(ImVec2(width, 5.0f));
                    }

                    ImGui::TreePop();
                    ImGui::Separator();
                }
            }

            ImGui::PopStyleVar(2);
        }
    };

    struct RenderSettingsPanel : public GuiPanel
    {
        float& basePointSize;
        float& clodFactor;

        explicit RenderSettingsPanel(float& basePointSize_, float& clodFactor_)
            : GuiPanel{ "Settings" }, basePointSize(basePointSize_), clodFactor(clodFactor_)
        {
        }

        void ui() override
        {
            ImGui::SeparatorText("Rendering");
            ImGui::SliderFloat("Point size", &basePointSize, 1.0f, 100.0f, "%.1f");
            ImGui::SliderFloat("Clod", &clodFactor, 0.0f, 0.5f, "%.01f");
        }
    };

    struct ThreadPoolPanel : public GuiPanel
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
            ImGui::SeparatorText("Activity");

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
                ImU32 lineColor = lerp_color(GuiColors::Background, GuiColors::Accent, recentActivity);
               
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