#include "ui/FrameWindow.hpp"

#include <imgui.h>

#include "ui/detail/IconsLucide.hpp"
#include "ui/DockingPlugin.hpp" // Dockspace

namespace ui
{

void FrameWindow::build(entt::registry& registry, entt::entity window)
{
	if (const Dockspace* dockspace = registry.try_get<Dockspace>(window))
	{
		ImGui::SetNextWindowDockID(dockspace->id, ImGuiCond_FirstUseEver);
	}

	// Tighter vertical window padding (less space above / below).
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(12.0f, 8.0f));
	const bool open = ImGui::Begin(ICON_LC_GAUGE " Frame", &isOpen);
	ImGui::PopStyleVar();
	if (open)
	{
		const ImGuiIO& io = ImGui::GetIO();

		// Smoothed by ImGui, so the reading stays legible instead of flickering
		// on every frame's jitter.
		const float fps = io.Framerate;
		const float ms = fps > 0.0f ? 1000.0f / fps : 0.0f;

		ImGui::Text("%.0f fps", fps);
		ImGui::SameLine();
		ImGui::TextDisabled("%.1f ms", ms);
	}
	ImGui::End();
}

} // namespace ui
