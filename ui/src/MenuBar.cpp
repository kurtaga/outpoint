#include "ui/MenuBar.hpp"

#include <cstdio>

#include <imgui.h>

#include "engine/MainPlugin.hpp"
#include "engine/PlatformPlugin.hpp"
#include "ui/UiPlugin.hpp" // Fonts

namespace ui
{

void MenuBar::build(entt::registry& registry, entt::entity window)
{
	if (!ImGui::BeginMainMenuBar())
	{
		return;
	}

	// TODO: make it configurable.
	if (ImGui::BeginMenu("File"))
	{
		if (ImGui::MenuItem("Open..."))
		{
			// TODO: the menu shouldn't know the formats.
			registry.ctx().get<entt::dispatcher>().enqueue(
				engine::FileDialogOpenEvent{ { "glTF binary", "glb" } });
		}

		if (ImGui::MenuItem("Exit"))
		{
			registry.ctx().get<entt::dispatcher>()
				.trigger<engine::EngineStopEvent>();
		}
		
		ImGui::EndMenu();
	}
	if (ImGui::BeginMenu("View"))
	{
		ImGui::EndMenu();
	}

	const float fps = ImGui::GetIO().Framerate;
	const float ms = fps > 0.0f ? 1000.0f / fps : 0.0f;

	const std::string fpsText = std::format("{:.0f} fps", fps);
	const std::string msText = std::format("{:.1f} ms", ms);

	constexpr float gap = 10.0f;

	ImGui::SetCursorPosX(ImGui::GetWindowWidth() -
		ImGui::CalcTextSize(fpsText.c_str()).x -
		ImGui::CalcTextSize(msText.c_str()).x - gap -
		ImGui::GetStyle().FramePadding.x * 2.0f);

	ImGui::TextUnformatted(fpsText.c_str());


	ImGui::SameLine(0.0f, gap);
	ImGui::TextDisabled("%s", msText.c_str());

	ImGui::EndMainMenuBar();
}

} // namespace ui