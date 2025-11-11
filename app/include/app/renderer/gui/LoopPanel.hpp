#pragma once

#include <numbers>        // for std::numbers::pi_v
#include "ecs/Loop.hpp"
#include "renderer/GuiPanel.hpp"
#include "imgui/imgui.h"

namespace app
{
    template <typename StateT>
    struct LoopPanel : public renderer::GuiPanel
    {
        ecs::Loop<StateT>& loop;

        explicit LoopPanel(ecs::Loop<StateT>& loop_)
            : GuiPanel{ "Loop" }, loop(loop_) {
        }

        void ui() override
        {
            const ecs::LoopSnapshot snapshot = loop.snapshot();

            if (snapshot.systems.empty())
            {
                ImGui::TextDisabled("No systems registered.");
                return;
            }

            // === PIE CHART ===
            ImGui::SeparatorText("Time distribution");

            const float radius = 75.0f;
            const ImVec2 cursor = ImGui::GetCursorScreenPos();
            const ImVec2 center(cursor.x + radius, cursor.y + radius);
            ImDrawList* drawList = ImGui::GetWindowDrawList();

            constexpr float PI = std::numbers::pi_v<float>;
            float startAngle = -PI / 2.0f; // start at 12 o’clock
            const double total = snapshot.totalDuration;

            static ImU32 colors[] = {
                IM_COL32(255, 99, 132, 255),
                IM_COL32(54, 162, 235, 255),
                IM_COL32(255, 206, 86, 255),
                IM_COL32(75, 192, 192, 255),
                IM_COL32(153, 102, 255, 255),
                IM_COL32(255, 159, 64, 255),
                IM_COL32(32, 159, 164, 255),
                IM_COL32(75, 250, 24, 255),
                IM_COL32(185, 59, 64, 255),
                IM_COL32(85, 59, 184, 255),
            };
            const int colorCount = IM_ARRAYSIZE(colors);

            const int arcResolution = 64; // smoother pie edges

            for (size_t i = 0; i < snapshot.systems.size(); ++i)
            {
                const auto& sys = snapshot.systems[i];
                const float fraction = (total > 0.0)
                    ? static_cast<float>(sys.lastDuration / total)
                    : 0.0f;

                if (fraction <= 0.0f)
                    continue;

                const float angleSpan = fraction * 2.0f * PI;
                const float endAngle = startAngle + angleSpan;

                // Build the path (center -> arc points)
                drawList->PathLineTo(center);
                drawList->PathArcTo(center, radius, startAngle, endAngle, arcResolution);
                drawList->PathFillConvex(colors[i % colorCount]);

                startAngle = endAngle;
            }

            // Outline for visual crispness
            drawList->AddCircle(center, radius, IM_COL32(255, 255, 255, 32), 64, 1.5f);

            // Add invisible area for layout
            ImGui::Dummy(ImVec2(radius * 2, radius * 2));
            ImGui::Spacing();

            // Optional labels (simple legend)
            for (size_t i = 0; i < snapshot.systems.size(); ++i)
            {
                const auto& sys = snapshot.systems[i];
                const float percent = (total > 0.0)
                    ? static_cast<float>((sys.lastDuration / total) * 100.0)
                    : 0.0f;

                ImGui::ColorButton(("##color" + std::to_string(i)).c_str(),
                    ImGui::ColorConvertU32ToFloat4(colors[i % colorCount]),
                    ImGuiColorEditFlags_NoTooltip | ImGuiColorEditFlags_NoDragDrop,
                    ImVec2(12, 12));

                ImGui::SameLine();
                ImGui::Text("%s (%.1f%%, %.2f ms)", sys.name.c_str(), percent, sys.lastDuration);
            }
        }
    };
}
