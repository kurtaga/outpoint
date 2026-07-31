#pragma once

#include <cfloat>
#include <cstdint>
#include <cstdio>
#include <string>

#include <imgui.h>

#include "engine/CameraPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/Relation.hpp"
#include "engine/UiPlugin.hpp"

namespace engine
{

// Content-only: draws itself as a collapsible section into whatever window is
// current (the Sidebar). It does not open a window of its own.
struct PointCloudPanel
{
	void build(entt::registry& registry, entt::entity window)
	{
		// Control styling: rounded frames, tighter padding, light grab on a
		// dark track, and no default-blue accent. Popped in popStyle().
		ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 5.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_GrabRounding, 4.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(8.0f, 4.0f));
		ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(8.0f, 8.0f));

		ImGui::PushStyleColor(ImGuiCol_FrameBg, IM_COL32(36, 36, 36, 255));
		ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, IM_COL32(46, 46, 46, 255));
		ImGui::PushStyleColor(ImGuiCol_FrameBgActive, IM_COL32(52, 52, 52, 255));
		ImGui::PushStyleColor(ImGuiCol_SliderGrab, IM_COL32(235, 235, 235, 255));
		ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, IM_COL32(255, 255, 255, 255));
		ImGui::PushStyleColor(ImGuiCol_Header, IM_COL32(40, 40, 40, 255));
		ImGui::PushStyleColor(ImGuiCol_HeaderHovered, IM_COL32(50, 50, 50, 255));
		ImGui::PushStyleColor(ImGuiCol_HeaderActive, IM_COL32(56, 56, 56, 255));
		ImGui::PushStyleColor(ImGuiCol_CheckMark, IM_COL32(235, 235, 235, 255));

		if (!ImGui::CollapsingHeader("Point cloud",
			ImGuiTreeNodeFlags_DefaultOpen))
		{
			popStyle();
			return;
		}

		const auto* renderedBy =
			registry.try_get<InverseRelation<RendersTo>>(window);
		if (!renderedBy)
		{
			ImGui::TextDisabled("No cameras render to this window.");
			popStyle();
			return;
		}

		std::uint32_t visible = 0;
		for (const entt::entity camera : renderedBy->sources)
		{
			if (const auto* count = registry.try_get<VisiblePointCount>(camera))
			{
				visible += *count;
			}
		}

		// Point count, right-aligned and dimmed, like a subtitle.
		const std::string pts = formatCount(visible) + " pts";
		rightAlign(ImGui::CalcTextSize(pts.c_str()).x);
		ImGui::TextDisabled("%s", pts.c_str());

		int cameraIndex = 0;
		for (const entt::entity camera : renderedBy->sources)
		{
			auto* settings = registry.try_get<PointCloudSettings>(camera);
			if (!settings)
			{
				continue;
			}

			ImGui::PushID(cameraIndex++);

			section("Kernel");
			if (ImGui::BeginTable("kernel", 3))
			{
				columns();

				// Shape (combo) as the first row, aligned with the sliders.
				const char* shapes[] = { "Square", "Disk" };
				int shape = static_cast<int>(settings->kernel.shape);
				ImGui::TableNextRow();
				ImGui::TableSetColumnIndex(0);
				ImGui::AlignTextToFramePadding();
				ImGui::TextUnformatted("Shape");
				ImGui::TableSetColumnIndex(1);
				ImGui::SetNextItemWidth(-FLT_MIN);
				if (ImGui::Combo("##shape", &shape, shapes, IM_ARRAYSIZE(shapes)))
				{
					settings->kernel.shape =
						static_cast<PointKernelShape>(shape);
				}

				sliderRow("Point size", "##size",
					&settings->kernel.size, 0.0f, 1.0f, "%.2f", "px");
				sliderRow("Distance growth", "##grow",
					&settings->kernel.distanceSizeGrowth, 0.0f, 1.0f, "%.3f");
				ImGui::EndTable();
			}

			section("Surface interpolation");
			bool on = settings->interpolation.has_value();
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted("Enabled");
			ImGui::SameLine(LABEL_WIDTH);
			if (toggle("##interp", &on))
			{
				if (on)
				{
					settings->interpolation = SurfaceInterpolation{};
				}
				else
				{
					settings->interpolation.reset();
				}
			}
			ImGui::SameLine();
			if (on)
			{
				ImGui::TextColored(ImVec4(0.18f, 0.80f, 0.44f, 1.0f), "on");
			}
			else
			{
				ImGui::TextDisabled("off");
			}

			if (settings->interpolation)
			{
				if (ImGui::BeginTable("interp", 3))
				{
					columns();
					sliderRow("Depth threshold", "##depth",
						&settings->interpolation->depthThreshold,
						0.0f, 1.0f, "%.3f");
					sliderRow("Falloff", "##falloff",
						&settings->interpolation->falloff, 0.0f, 100.0f, "%.1f");
					ImGui::EndTable();
				}
			}

			ImGui::PopID();
		}

		// reset link, right-aligned and dimmed.
		rightAlign(ImGui::CalcTextSize("reset").x +
			ImGui::GetStyle().FramePadding.x * 2.0f);
		ImGui::PushStyleColor(ImGuiCol_Button, IM_COL32(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, IM_COL32(255, 255, 255, 20));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, IM_COL32(255, 255, 255, 40));
		ImGui::PushStyleColor(ImGuiCol_Text, IM_COL32(120, 120, 120, 255));
		if (ImGui::SmallButton("reset"))
		{
			for (const entt::entity camera : renderedBy->sources)
			{
				if (auto* settings = registry.try_get<PointCloudSettings>(camera))
				{
					*settings = PointCloudSettings{};
				}
			}
		}
		ImGui::PopStyleColor(4);

		popStyle();
	}

private:
	static constexpr float LABEL_WIDTH = 110.0f;
	static constexpr float VALUE_WIDTH = 64.0f;

	// Pops the styling pushed at the top of build() (keep counts in sync).
	static void popStyle()
	{
		ImGui::PopStyleColor(9);
		ImGui::PopStyleVar(4);
	}

	// A quiet section label (no rule/line), with a little breathing room.
	static void section(const char* name)
	{
		ImGui::Spacing();
		ImGui::TextDisabled("%s", name);
		ImGui::Spacing();
	}

	// Three columns: label | slider (stretch) | value.
	static void columns()
	{
		ImGui::TableSetupColumn("l", ImGuiTableColumnFlags_WidthFixed, LABEL_WIDTH);
		ImGui::TableSetupColumn("s", ImGuiTableColumnFlags_WidthStretch);
		ImGui::TableSetupColumn("v", ImGuiTableColumnFlags_WidthFixed, VALUE_WIDTH);
	}

	// Move the cursor so an item of the given width ends at the right edge.
	static void rightAlign(float itemWidth)
	{
		ImGui::SetCursorPosX(ImGui::GetCursorPosX() +
			ImGui::GetContentRegionAvail().x - itemWidth);
	}

	// Right-aligned value with an optional dimmed unit, within the cell.
	static void valueCell(const char* text, const char* unit)
	{
		const ImGuiStyle& style = ImGui::GetStyle();
		ImGui::AlignTextToFramePadding();
		const float unitWidth = unit
			? ImGui::CalcTextSize(unit).x + style.ItemInnerSpacing.x
			: 0.0f;
		rightAlign(ImGui::CalcTextSize(text).x + unitWidth);
		ImGui::TextUnformatted(text);
		if (unit)
		{
			ImGui::SameLine(0.0f, style.ItemInnerSpacing.x);
			ImGui::TextDisabled("%s", unit);
		}
	}

	static void sliderRow(const char* label, const char* id, float* value,
		float low, float high, const char* format, const char* unit = nullptr)
	{
		ImGui::TableNextRow();

		ImGui::TableSetColumnIndex(0);
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted(label);

		ImGui::TableSetColumnIndex(1);
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::SliderFloat(id, value, low, high, ""); // value shown in column 2

		ImGui::TableSetColumnIndex(2);
		char buffer[32];
		std::snprintf(buffer, sizeof(buffer), format, *value);
		valueCell(buffer, unit);
	}

	// A pill toggle drawn with the window draw list (ImGui has no switch).
	static bool toggle(const char* id, bool* on)
	{
		const float height = ImGui::GetFrameHeight() * 0.9f;
		const float width = height * 1.7f;
		const float radius = height * 0.5f;
		const ImVec2 pos = ImGui::GetCursorScreenPos();

		ImGui::InvisibleButton(id, ImVec2(width, height));
		bool changed = false;
		if (ImGui::IsItemClicked())
		{
			*on = !*on;
			changed = true;
		}

		ImDrawList* drawList = ImGui::GetWindowDrawList();
		const ImU32 track = *on
			? IM_COL32(46, 204, 113, 255)
			: IM_COL32(70, 70, 70, 255);
		drawList->AddRectFilled(pos,
			ImVec2(pos.x + width, pos.y + height), track, radius);
		const float knobX = *on ? (pos.x + width - radius) : (pos.x + radius);
		drawList->AddCircleFilled(ImVec2(knobX, pos.y + radius),
			radius - 2.0f, IM_COL32(255, 255, 255, 255));

		return changed;
	}

	static std::string formatCount(std::uint32_t count)
	{
		char buffer[32];
		if (count >= 1'000'000)
		{
			std::snprintf(buffer, sizeof(buffer), "%.1fM", count / 1'000'000.0);
		}
		else if (count >= 1'000)
		{
			std::snprintf(buffer, sizeof(buffer), "%.1fK", count / 1'000.0);
		}
		else
		{
			std::snprintf(buffer, sizeof(buffer), "%u", count);
		}
		return buffer;
	}
};

} // namespace engine
