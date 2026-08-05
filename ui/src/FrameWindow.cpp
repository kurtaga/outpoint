#include "ui/FrameWindow.hpp"

#include <algorithm>
#include <cstdio>

#include <imgui.h>

#include "ui/detail/IconsLucide.hpp"
#include "ui/DockingPlugin.hpp" // Dockspace

namespace ui
{

namespace // anonymous
{

// Frame-time sparkline: a white line over darkblack ms grid lines, gray
// labels (palette colours only).
void draw_sparkline(const float* values, int count, int offset, float height)
{
	const ImVec2 origin = ImGui::GetCursorScreenPos();
	const float width = ImGui::GetContentRegionAvail().x;
	if (width <= 0.0f || height <= 0.0f || count < 2)
	{
		return;
	}

	ImGui::Dummy(ImVec2(width, height)); // reserve layout space

	ImDrawList* drawList = ImGui::GetWindowDrawList();
	const ImU32 gridColor = ImGui::GetColorU32(ImGuiCol_Border);        // darkblack
	const ImU32 labelColor = ImGui::GetColorU32(ImGuiCol_TextDisabled); // gray
	const ImU32 lineColor = ImGui::GetColorU32(ImGuiCol_Text);          // white
	const float baseline = origin.y + height;

	const float maxMs = 1000.0f / 30.0f; // 30 FPS sits at the top

	// Grid lines at common frame budgets, labelled in ms (top-left).
	const float marks[] = { 1000.0f / 120.0f, 1000.0f / 60.0f, 1000.0f / 30.0f };
	for (const float ms : marks)
	{
		const float y = baseline - (ms / maxMs) * height;
		drawList->AddLine(ImVec2(origin.x, y),
			ImVec2(origin.x + width, y), gridColor, 2.0f);

		char buffer[16];
		std::snprintf(buffer, sizeof(buffer), "%.0f ms", ms);
		drawList->AddText(ImVec2(origin.x + 3.0f, y + 1.0f),
			labelColor, buffer);
	}

	// White frame-time line, clamped to the top of the graph.
	ImVec2 prev;
	for (int i = 0; i < count; ++i)
	{
		const float value = std::min(values[(offset + i) % count], maxMs);
		const float x = origin.x + (float(i) / float(count - 1)) * width;
		const float y = baseline - (value / maxMs) * height;
		const ImVec2 point(x, y);

		if (i > 0)
		{
			drawList->AddLine(prev, point, lineColor, 1.5f);
		}
		prev = point;
	}
}

} // anonymous namespace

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

		ImGui::Dummy(ImVec2(0.0f, 12.0f)); // gap between the reading and graph
		draw_sparkline(frameMs, sampleCount, sampleOffset,
			ImGui::GetContentRegionAvail().y);
	}
	ImGui::End();
}

} // namespace ui
