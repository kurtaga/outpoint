#include "ui/DockingPlugin.hpp"

#include <imgui.h>
#include <imgui_internal.h>

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "ui/UiPlugin.hpp"

namespace ui
{

namespace // anonymous
{

void build_dockspace(entt::registry& registry)
{
	for (auto [window, imguiContext, dockSpace] :
		registry.view<ImGuiContext*, DockSpace>().each())
	{
		ImGuiDockNodeFlags flags = ImGuiDockNodeFlags_NoWindowMenuButton |
			ImGuiDockNodeFlags_NoCloseButton;

		if (dockSpace.isLocked)
		{
			flags |= ImGuiDockNodeFlags_NoResize |
				ImGuiDockNodeFlags_NoUndocking |
				ImGuiDockNodeFlags_NoDockingSplit;
		}

		if (!dockSpace.isTabBarVisible)
		{
			flags |= ImGuiDockNodeFlags_NoTabBar;
		}

		ImGui::SetCurrentContext(imguiContext);
		if (!ImGui::GetIO().BackendRendererUserData)
		{
			continue;
		}

		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		const float margin = ImGui::GetStyle().DockingSeparatorSize;

		ImGui::SetNextWindowPos(viewport->WorkPos);
		ImGui::SetNextWindowSize(viewport->WorkSize);
		ImGui::PushStyleColor(
			ImGuiCol_WindowBg, ImGui::GetStyleColorVec4(ImGuiCol_Separator));
		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		ImGui::Begin("##DockHost", nullptr,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
				ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
				ImGuiWindowFlags_NoDocking |
				ImGuiWindowFlags_NoBringToFrontOnFocus |
				ImGuiWindowFlags_NoNavFocus);
		ImGui::PopStyleVar(3);

		// Top padding, matching docking separator (to the menu bar).
		ImGui::SetCursorPosY(ImGui::GetCursorPosY() + margin);

		dockSpace.id = ImGui::GetID("DockSpace");

		ImGui::DockSpace(dockSpace.id, ImVec2(0.0f, 0.0f), flags);

		ImGui::End();
		ImGui::PopStyleColor();
	}
}

} // anonymous namespace

void DockingPlugin::require(engine::Engine& engine)
{
	OP_REQUIRE_PLUGIN(DockingPlugin, UiPlugin);
}

void DockingPlugin::build(engine::Engine& engine)
{
	OP_ADD_SYSTEM(engine::Main, engine::PreUpdate, build_dockspace)
		.in<BuildSet>()
		.before<DockBuildSet>();
}

} // namespace ui
