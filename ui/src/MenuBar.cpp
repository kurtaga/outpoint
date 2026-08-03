#include "ui/MenuBar.hpp"

#include <imgui.h>

#include "engine/MainPlugin.hpp"

namespace ui
{

void MenuBar::build(entt::registry& registry, entt::entity /*window*/)
{
	if (!ImGui::BeginMainMenuBar())
	{
		return;
	}
	if (ImGui::BeginMenu("File"))
	{
		if (ImGui::MenuItem("Exit"))
		{
			registry.ctx().get<entt::dispatcher>()
				.trigger<engine::EngineStopEvent>();
		}

		ImGui::EndMenu();
	}

	// const double avgFps = registry.ctx().get<core::Time>().averageFps();
	// const double avgMspf = avgFps > 0.0 ? 1000.0 / avgFps : 0.0;
	// const std::string stats =
	// 	std::format("{:.0f} fps ({:.1f} ms)", avgFps, avgMspf);
	// ImGui::SetCursorPosX(ImGui::GetWindowWidth() -
	// 	ImGui::CalcTextSize(stats.c_str()).x -
	// 	ImGui::GetStyle().FramePadding.x * 2.0f);
	// ImGui::TextDisabled("%s", stats.c_str());

	ImGui::EndMainMenuBar();
}

} // namespace ui
