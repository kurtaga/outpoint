#pragma once

// ImGui types are not in any namespace.
struct ImGuiContext;

namespace ui::detail
{

// TODO: think about sharing font atlas (micro optimization).

ImGuiContext* create_imgui_context();

void destroy_imgui_context(ImGuiContext* context);

} // namespace ui::detail