#pragma once


#include <format>
#include <numeric>

#include "imgui/imgui.h"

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
        ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize |
            ImGuiWindowFlags_NoCollapse;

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
        // Draw actual components
        virtual void ui() = 0;
    };
}