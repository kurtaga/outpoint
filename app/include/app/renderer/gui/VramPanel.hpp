#pragma once

#include <string>

#include "renderer/GuiPanel.hpp"
#include "renderer/VramHeap.hpp"

namespace app
{
    struct VramPanel : public renderer::GuiPanel
    {
        renderer::VramHeap& vramHeap;

        explicit VramPanel(renderer::VramHeap& vramHeap_)
            : renderer::GuiPanel{ "Vram" }, vramHeap(vramHeap_)
        {
        }

        void ui() override
        {
            const renderer::VramHeapSnapshot heapSnap = vramHeap.snapshot();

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

            float capacityRatio = (float)heapSnap.totalBytes / (float)heapSnap.maxHeapSize;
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
            for (const renderer::VramPoolSnapshot& poolSnap : heapSnap.pools)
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
                        const renderer::VramPageSnapshot& pageSnap = poolSnap.pages[i];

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
                            renderer::GuiColors::Accent);

                        for (const renderer::VramRange& range : pageSnap.freeRanges)
                        {
                            float x1 = freePos.x + (float)range.offset / (float)pageSnap.totalBytes * width;
                            float x2 = freePos.x + (float)(range.offset + range.size) / (float)pageSnap.totalBytes * width;
                            ImVec2 p1(x1, freePos.y);
                            ImVec2 p2(x2, freePos.y + height);

                            // Draw free range
                            dl->AddRectFilled(p1, p2, renderer::GuiColors::Background);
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
}