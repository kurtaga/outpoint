#pragma once

// Reusable building blocks for property panels. In ImGui's own vocabulary the
// primitives (slider, combo, checkbox) are "widgets"; these compose them into
// aligned two-column "property" rows and grouped categories. Call them between
// ImGui::Begin/End of a panel.

namespace ui
{

// Two-column (label | control) property table. Returns false if the table
// could not begin — in that case don't add rows or call end_properties().
bool begin_properties(const char* id);
void end_properties();

// A labelled group of rows: an enable checkbox + semi-bold heading (the title
// carries its own icon), then its rows indented beneath it — greyed out while
// *enabled is false. Pair with end_category().
void begin_category(const char* title, bool* enabled);
void end_category();

// Like begin_category but without the enable checkbox: just a semi-bold heading
// with its rows beneath, aligned with the categories. Pair with end_section().
void begin_section(const char* title);
void end_section();

void property_slider(const char* label, float* value, float min, float max,
	const char* format);
void property_int(const char* label, int* value, int min, int max);
void property_combo(const char* label, int* current,
	const char* const items[], int count);
void property_toggle(const char* label, bool* on);

} // namespace ui
