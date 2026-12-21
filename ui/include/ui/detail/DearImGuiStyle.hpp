#pragma once

#include <imgui.h>

#include "math/Color.hpp"
#include "ui/UiPlugin.hpp" // for Pallete

namespace ui::style
{
namespace detail
{

constexpr ImVec4 to_imvec4(const math::Color& color)
{
	return ImVec4(color.r, color.g, color.b, color.a);
}

} // namespace detail

inline void apply(const Palette& palette)
{
	const ImVec4 background = detail::to_imvec4(palette.background);
	const ImVec4 window = detail::to_imvec4(palette.window);
	const ImVec4 input = detail::to_imvec4(palette.input);
	const ImVec4 muted = detail::to_imvec4(palette.muted);
	const ImVec4 text = detail::to_imvec4(palette.text);
	constexpr ImVec4 transparent{0.0f, 0.0f, 0.0f, 0.0f};

	ImGuiStyle& style = ImGui::GetStyle();
	ImVec4* colors = style.Colors;

	style.WindowRounding = 0.0f;
	style.ChildRounding = 0.0f;
	style.FrameRounding = 0.0f;
	style.PopupRounding = 0.0f;
	style.GrabRounding = 5.0f;
	style.TabRounding = 0.0f;
	style.ScrollbarRounding = 5.0f;
	style.WindowPadding = ImVec2(12, 12);
	style.FramePadding = ImVec2(8, 5);
	style.ItemSpacing = ImVec2(9, 7);
	style.WindowBorderSize = 0.0f;
	style.FrameBorderSize = 0.0f;
	style.TabBorderSize = 0.0f;
	style.TabBarBorderSize = 0.0f;
	style.TabBarOverlineSize = 0.0f;
	style.DockingSeparatorSize = 8.0f;

	// Text.
	colors[ImGuiCol_Text] = text;
	colors[ImGuiCol_TextDisabled] = muted;
	colors[ImGuiCol_TextLink] = text;
	colors[ImGuiCol_TextSelectedBg] = text;

	// Windows.
	colors[ImGuiCol_WindowBg] = window;
	colors[ImGuiCol_ChildBg] = window;
	colors[ImGuiCol_PopupBg] = window;
	colors[ImGuiCol_MenuBarBg] = window;
	colors[ImGuiCol_TitleBg] = window;
	colors[ImGuiCol_TitleBgActive] = window;
	colors[ImGuiCol_TitleBgCollapsed] = window;
	colors[ImGuiCol_ScrollbarBg] = window;

	// Borders.
	colors[ImGuiCol_Border] = background;
	colors[ImGuiCol_BorderShadow] = window;

	// Inputs.
	colors[ImGuiCol_FrameBg] = input; // black drag/input fields
	colors[ImGuiCol_FrameBgHovered] = input;
	colors[ImGuiCol_FrameBgActive] = input;
	colors[ImGuiCol_CheckMark] = text;
	colors[ImGuiCol_CheckboxSelectedBg] = input;
	colors[ImGuiCol_SliderGrab] = background;
	colors[ImGuiCol_SliderGrabActive] = background;
	colors[ImGuiCol_InputTextCursor] = text;
	colors[ImGuiCol_ScrollbarGrab] = background;
	colors[ImGuiCol_ScrollbarGrabHovered] = background;
	colors[ImGuiCol_ScrollbarGrabActive] = background;

	// Buttons.
	colors[ImGuiCol_Button] = window;
	colors[ImGuiCol_ButtonHovered] = window;
	colors[ImGuiCol_ButtonActive] = window;

	// Headers.
	colors[ImGuiCol_Header] = input;              // selected row
	colors[ImGuiCol_HeaderHovered] = transparent; // no row hover effect
	colors[ImGuiCol_HeaderActive] = input;

	// Separators.
	colors[ImGuiCol_Separator] = background;
	colors[ImGuiCol_SeparatorHovered] = background;
	colors[ImGuiCol_SeparatorActive] = background;

	// Resize grips.
	colors[ImGuiCol_ResizeGrip] = background;
	colors[ImGuiCol_ResizeGripHovered] = background;
	colors[ImGuiCol_ResizeGripActive] = background;

	// Tabs.
	colors[ImGuiCol_Tab] = window;
	colors[ImGuiCol_TabHovered] = window;
	colors[ImGuiCol_TabSelected] = window;
	colors[ImGuiCol_TabSelectedOverline] = transparent;
	colors[ImGuiCol_TabDimmed] = window;
	colors[ImGuiCol_TabDimmedSelected] = window;
	colors[ImGuiCol_TabDimmedSelectedOverline] = transparent;

	// Docking.
	colors[ImGuiCol_DockingPreview] = background;
	colors[ImGuiCol_DockingEmptyBg] = window;

	// Plots.
	colors[ImGuiCol_PlotLines] = muted;
	colors[ImGuiCol_PlotLinesHovered] = text;
	colors[ImGuiCol_PlotHistogram] = muted;
	colors[ImGuiCol_PlotHistogramHovered] = text;

	// Tables.
	colors[ImGuiCol_TableHeaderBg] = window;
	colors[ImGuiCol_TableBorderStrong] = background;
	colors[ImGuiCol_TableBorderLight] = background;
	colors[ImGuiCol_TableRowBg] = window;
	colors[ImGuiCol_TableRowBgAlt] = background; // zebra striping

	// Misc.
	colors[ImGuiCol_TreeLines] = background;
	colors[ImGuiCol_DragDropTarget] = background;
	colors[ImGuiCol_DragDropTargetBg] = background;
	colors[ImGuiCol_UnsavedMarker] = background;
	colors[ImGuiCol_NavCursor] = background;
	colors[ImGuiCol_NavWindowingHighlight] = background;
	colors[ImGuiCol_NavWindowingDimBg] = background;
	colors[ImGuiCol_ModalWindowDimBg] = background;
}

} // namespace ui::style
