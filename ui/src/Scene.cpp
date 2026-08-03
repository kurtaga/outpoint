#include "ui/Scene.hpp"

#include <imgui.h>

#include "ui/detail/IconsLucide.hpp"
#include "ui/DockingPlugin.hpp" // Dockspace

namespace ui
{

void Scene::build(entt::registry& registry, entt::entity window)
{
	if (const Dockspace* dockspace = registry.try_get<Dockspace>(window))
	{
		ImGui::SetNextWindowDockID(dockspace->id, ImGuiCond_FirstUseEver);
	}

	ImGui::Begin(ICON_LC_BOXES " Scene");
	// Empty for now.
	ImGui::End();
}

} // namespace ui
