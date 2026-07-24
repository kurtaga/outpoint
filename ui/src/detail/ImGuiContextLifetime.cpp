#include "ui/detail/ImGuiContextLifetime.hpp"

#include <imgui.h>

namespace ui::detail
{

ImGuiContext* create_imgui_context()
{
	// Check the version only on the first create.
	static bool versionChecked = false;
	if (!versionChecked)
	{
		IMGUI_CHECKVERSION();
		versionChecked = true;
	}

	// ImGui::CreateContext sets the new context as current implicitly.
	return ImGui::CreateContext();
}

void destroy_imgui_context(ImGuiContext* context)
{
	ImGui::DestroyContext(context);
}

} // namespace ui::detail