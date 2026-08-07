#include "ui/FrameWindow.hpp"

#include <algorithm>
#include <cstdio>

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
		ImGuiIO& io = ImGui::GetIO();

		// Record this frame (instantaneous, so the graph shows real spikes).
		frameMs[sampleOffset] = io.DeltaTime * 1000.0f;
		sampleOffset = (sampleOffset + 1) % sampleCount;

		const float fps = io.Framerate;                    // smoothed
		const float avgMs = fps > 0.0f ? 1000.0f / fps : 0.0f;

		// fps, then ms right next to it, above the graph.
		ImGui::Text("%.0f fps", fps);
		ImGui::SameLine();
		ImGui::TextDisabled("%.1f ms", avgMs);
	}
	ImGui::End();
}

} // namespace ui
