#pragma once

#include <string>
#include <format>

#include "imgui/imgui.h"
#include "core/Timer.hpp"
#include "renderer/Vram.hpp"

namespace renderer
{
    struct GuiColors
    {
        static constexpr ImU32 White = IM_COL32(230, 230, 230, 255);
        static constexpr ImU32 Black = IM_COL32(21, 21, 21, 255);
        static constexpr ImU32 Background = IM_COL32(115, 115, 115, 255);
        static constexpr ImU32 Accent = IM_COL32(36, 141, 240, 255);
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

            if (ImGui::Begin(title.c_str(), nullptr, flags))
            {
                onDraw();
            }

            ImGui::End();
        }

    protected:
        virtual void onDraw() = 0;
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

        void onDraw() override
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
        }
    };

    struct VramPanel : public GuiPanel
    {
        renderer::Vram& vram;

        explicit VramPanel(renderer::Vram& vram_)
            : GuiPanel{ "Vram" }, vram(vram_) {
        }

        void onDraw() override
        {
            const auto vramSnap = vram.snapshot();
            const VramHeapSnapshot& heapSnap = vramSnap.heap;
            const VramResidencySnapshot& residencySnap = vramSnap.residency;

            // Style setup
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6, 4));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8, 4));
            ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.18f, 0.18f, 0.20f, 1.0f));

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

            ImGui::Text("Handles:"); ImGui::NextColumn();
            ImGui::Text("%zu", vramSnap.numberOfHandles);
            ImGui::NextColumn();

            ImGui::Text("Active segments:"); ImGui::NextColumn();
            ImGui::Text("%zu / %zu", residencySnap.residents, residencySnap.residentSegments.size());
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
                        // where next ImGui Item will be place
                        ImVec2 position = ImGui::GetCursorScreenPos(); 

                        float width = 450.0f;
                        float height = 18.0f;
                        dl->AddRectFilled(
                            position,
                            ImVec2(position.x + width, position.y + height),
                            GuiColors::Background
                        );

                        // Draw resident segments
                        for (const VramResidentSegmentSnapshot& residentSegment : residencySnap.residentSegments)
                        {
                            if (residentSegment.pageIndex != i)
                            {
                                continue;
                            }

                            float x1 = position.x
                                + (float)residentSegment.offset / (float)pageSnap.totalBytes
                                * width;
                            float x2 = position.x
                                + (float)(residentSegment.offset + residentSegment.size)
                                / (float)pageSnap.totalBytes * width;

                            ImVec2 p1(x1, position.y);
                            ImVec2 p2(x2, position.y + height);

                            ImU32 color = lerp_color(
                                GuiColors::Background,
                                GuiColors::Accent,
                                residentSegment.lastAccessNorm
                            );

                            // Filled rectangle
                            dl->AddRectFilled(p1, p2, color);

                            // Border
                            dl->AddRect(p1, p2, GuiColors::White,
                                0.0f, // rounding
                                0, // no flags
                                1.0f // thickness (in pixels)
                            );

                            ImGui::PushID(static_cast<int>(i * 100 + residentSegment.id));
                            ImGui::SetCursorScreenPos(p1);
                            ImGui::InvisibleButton("segment_hover", ImVec2(p2.x - p1.x, p2.y - p1.y));

                            if (ImGui::IsItemHovered())
                            {
                                ImGui::BeginTooltip();
                                ImGui::Text("Id: %zu", residentSegment.id);
                                ImGui::Text("Offset: %zu bytes", residentSegment.offset);
                                ImGui::Text("Size: %.2f KiB", core::to_KiB(residentSegment.size));
                                ImGui::Text("Last Access: %.2f%% recent", residentSegment.lastAccessNorm * 100.0f);
                                ImGui::EndTooltip();
                            }

                            ImGui::PopID();
                        }

                        // After drawing, manually advance ImGui's cursor
                        ImGui::Dummy(ImVec2(width, height + 4));

                        //// --- Bottom bar: free ranges ---
                        //ImVec2 freePos = ImGui::GetCursorScreenPos();
                        //dl->AddRectFilled(freePos, ImVec2(freePos.x + width, freePos.y + height), GuiColors::Accent);

                        //for (const VramRange& range : pageSnap.freeRanges)
                        //{
                        //    float x1 = freePos.x + (float)range.offset / (float)pageSnap.totalBytes * width;
                        //    float x2 = freePos.x + (float)(range.offset + range.size) / (float)pageSnap.totalBytes * width;
                        //    ImVec2 p1(x1, freePos.y);
                        //    ImVec2 p2(x2, freePos.y + height);

                        //    dl->AddRectFilled(p1, p2, IM_COL32(90, 220, 100, 255)); // green for free
                        //    //dl->AddRect(p1, p2, GuiColors::Black);
                        //}

                        //// --- Advance cursor after both bars ---
                        //ImGui::Dummy(ImVec2(width, height * 2 + 6 * 2));
                    }

                    ImGui::TreePop();
                    ImGui::Separator();
                }
            }

            ImGui::PopStyleColor();
            ImGui::PopStyleVar(2);
        }
    };
}