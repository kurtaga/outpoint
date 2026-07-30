#include "ui/Widgets.hpp"

#include <cstdint>

#include <imgui.h>

#include "math/Color.hpp"
#include "ui/Palette.hpp"

namespace ui
{

namespace // anonymous
{

// Property rows are a 4-column grid so everything lines up; the edge columns
// are reserved slots for per-row icons / controls (empty for now):
//   [slot] [label] [input] [slot]   with stretch weights 1 : 3 : 3 : 1.
constexpr float EDGE_COL_WEIGHT = 1.0f;
constexpr float MIDDLE_COL_WEIGHT = 3.0f;

constexpr float ROW_SPACING = 4.0f; // vertical padding around each row
constexpr float CHECK_PAD = 4.0f;   // padding to the left of a category checkbox
constexpr float CHECK_GAP = 8.0f;   // gap between the checkbox and its title
constexpr float CHECK_INSET = 1.0f; // shrink the category checkbox by this per edge
constexpr float SLIDER_KNOB_RADIUS = 6.0f; // the little circle you drag on a slider

ImVec4 to_imvec4(const math::Color& color)
{
	return ImVec4(color.r, color.g, color.b, color.a);
}

// A pill toggle (id-scoped by the caller).
void draw_toggle(const char* id, bool* on)
{
	const float height = ImGui::GetFrameHeight();
	const float width = height * 1.8f;
	const float radius = height * 0.5f;
	const ImVec2 pos = ImGui::GetCursorScreenPos();

	ImGui::PushID(id);
	if (ImGui::InvisibleButton("##toggle", ImVec2(width, height)))
	{
		*on = !*on;
	}
	ImGui::PopID();

	ImDrawList* draw = ImGui::GetWindowDrawList();
	const ImU32 track = *on
		? IM_COL32(200, 200, 200, 255)
		: IM_COL32(8, 8, 8, 255);
	draw->AddRectFilled(pos, ImVec2(pos.x + width, pos.y + height), track,
		radius);
	const float knobX = *on ? (pos.x + width - radius) : (pos.x + radius);
	draw->AddCircleFilled(ImVec2(knobX, pos.y + radius), radius - 2.0f,
		IM_COL32(255, 255, 255, 255));
}

// Where a category's title text begins — [pad][checkbox][pad] — so its rows can
// line up under it. The checkbox is a square of the frame height, shrunk by
// CHECK_INSET per edge.
float category_indent()
{
	return CHECK_PAD + (ImGui::GetFrameHeight() - 2.0f * CHECK_INSET) + CHECK_GAP;
}

// Writes the [label] column and stops in the [input] column with its width set
// to fill. Scopes the row's ids with PushID(label); end_row() pops.
void begin_row(const char* label)
{
	ImGui::PushID(label);

	ImGui::TableNextColumn(); // label
	ImGui::AlignTextToFramePadding();
	ImGui::PushStyleColor(ImGuiCol_Text,
		to_imvec4(math::Color::fromHex(palette::GRAY)));
	ImGui::TextUnformatted(label);
	ImGui::PopStyleColor();

	ImGui::TableNextColumn(); // input
	ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x);
}

void end_row()
{
	ImGui::TableNextColumn(); // trailing slot (reserved, empty)
	ImGui::PopID();
}

// Runs the slider with its rectangular grab hidden (transparent) but sized to
// our circle, so ImGui's hit-testing lines up with the circle we draw over it.
[[maybe_unused]] void push_circle_grab()
{
	ImGui::PushStyleVar(ImGuiStyleVar_GrabMinSize, 2.0f * SLIDER_KNOB_RADIUS);
	ImGui::PushStyleColor(ImGuiCol_SliderGrab, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
	ImGui::PushStyleColor(ImGuiCol_SliderGrabActive,
		ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
}

[[maybe_unused]] void pop_circle_grab()
{
	ImGui::PopStyleColor(2);
	ImGui::PopStyleVar();
}

// Draws the draggable circle at fraction t in [0,1] of the last slider's frame,
// matching ImGui's grab travel (inset by grab padding + the knob radius).
[[maybe_unused]] void draw_slider_knob(float t)
{
	const ImVec2 frameMin = ImGui::GetItemRectMin();
	const ImVec2 frameMax = ImGui::GetItemRectMax();

	const float grabPadding = 2.0f; // ImGui's hardcoded slider grab padding
	const float usable =
		(frameMax.x - frameMin.x) - 2.0f * grabPadding - 2.0f * SLIDER_KNOB_RADIUS;

	t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
	const float cx = frameMin.x + grabPadding + SLIDER_KNOB_RADIUS + t * usable;
	const float cy = (frameMin.y + frameMax.y) * 0.5f;

	ImGui::GetWindowDrawList()->AddCircleFilled(ImVec2(cx, cy),
		SLIDER_KNOB_RADIUS,
		ImGui::GetColorU32(to_imvec4(math::Color::fromHex(palette::WHITE))));
}

// Show the horizontal-resize cursor while the last item (a slider) is hovered or
// being dragged, the DCC/engine convention that signals "drag me left/right".
void show_drag_cursor()
{
	if (ImGui::IsItemHovered() || ImGui::IsItemActive())
	{
		ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeEW);
	}
}

} // anonymous namespace

bool begin_properties(const char* id)
{
	ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(0.0f, ROW_SPACING));
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 3.0f));

	if (!ImGui::BeginTable(id, 3))
	{
		ImGui::PopStyleVar(2);
		return false;
	}

	ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthStretch,
		MIDDLE_COL_WEIGHT);
	ImGui::TableSetupColumn("input", ImGuiTableColumnFlags_WidthStretch,
		MIDDLE_COL_WEIGHT);
	ImGui::TableSetupColumn("slot_r", ImGuiTableColumnFlags_WidthStretch,
		EDGE_COL_WEIGHT);
	return true;
}

void end_properties()
{
	ImGui::EndTable();
	ImGui::PopStyleVar(2);
}

// A category: an enable checkbox, then a semi-bold heading (the title carries
// its icon). Its rows are greyed out while disabled.
void begin_category(const char* title, bool* enabled)
{
	// Gap above the heading (also pads the first category off the panel top).
	ImGui::Dummy(ImVec2(0.0f, 4.0f));

	// A slightly smaller checkbox: tighten its frame padding. The title shares
	// the same padding so the two stay vertically aligned.
	const ImVec2 framePad = ImGui::GetStyle().FramePadding;
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
		ImVec2(framePad.x, framePad.y - CHECK_INSET));

	ImGui::Indent(CHECK_PAD); // padding to the left of the checkbox
	ImGui::PushID(title);
	ImGui::Checkbox("##enabled", enabled);
	ImGui::PopID();

	ImGui::SameLine(0.0f, CHECK_GAP); // padding between checkbox and title
	ImGui::AlignTextToFramePadding();

	// Semi-bold heading. Fonts[2] = semi-bold by the ui module's convention;
	// fall back to the current font if it isn't loaded.
	ImFont* semiBold = ImGui::GetIO().Fonts->Fonts.Size > 2
		? ImGui::GetIO().Fonts->Fonts[2]
		: nullptr;
	ImGui::PushFont(semiBold, 0.0f);
	ImGui::TextUnformatted(title);
	ImGui::PopFont();

	ImGui::PopStyleVar();
	ImGui::Unindent(CHECK_PAD);        // undo the checkbox's left padding
	ImGui::Indent(category_indent());  // line rows up under the title
	ImGui::BeginDisabled(!*enabled);
}

void end_category()
{
	ImGui::EndDisabled();
	ImGui::Unindent(category_indent());
}

// A heading with no enable checkbox. Indented like a category so its heading and
// rows line up with the checkboxed ones.
void begin_section(const char* title)
{
	ImGui::Dummy(ImVec2(0.0f, 4.0f));
	ImGui::Indent(category_indent());

	ImFont* semiBold = ImGui::GetIO().Fonts->Fonts.Size > 2
		? ImGui::GetIO().Fonts->Fonts[2]
		: nullptr;
	ImGui::PushFont(semiBold, 0.0f);
	ImGui::TextUnformatted(title);
	ImGui::PopFont();
}

void end_section()
{
	ImGui::Unindent(category_indent());
}

void property_slider(const char* label, float* value, float min, float max,
	const char* format)
{
	begin_row(label);
	// TODO: white circle knob disabled for now — using ImGui's default grab.
	// push_circle_grab();
	ImGui::SliderFloat("##value", value, min, max, format);
	show_drag_cursor();
	// pop_circle_grab();
	// draw_slider_knob(max > min ? (*value - min) / (max - min) : 0.0f);
	end_row();
}

void property_int(const char* label, int* value, int min, int max)
{
	begin_row(label);
	// TODO: white circle knob disabled for now — using ImGui's default grab.
	// push_circle_grab();
	ImGui::SliderInt("##value", value, min, max);
	show_drag_cursor();
	// pop_circle_grab();
	// draw_slider_knob(max > min
	// 	? static_cast<float>(*value - min) / static_cast<float>(max - min)
	// 	: 0.0f);
	end_row();
}

void property_combo(const char* label, int* current,
	const char* const items[], int count)
{
	begin_row(label);
	ImGui::Combo("##value", current, items, count);
	end_row();
}

// A pill toggle + an on/off label, drawn in the input column.
void property_toggle(const char* label, bool* on)
{
	begin_row(label);
	draw_toggle("value", on);
	ImGui::SameLine();
	ImGui::TextUnformatted(*on ? "on" : "off");
	end_row();
}

} // namespace ui
