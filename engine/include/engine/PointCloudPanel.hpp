#pragma once

#include <cstdint>

#include <imgui.h>

#include "engine/CameraPlugin.hpp"
#include "engine/PointCloudPlugin.hpp"
#include "engine/Relation.hpp"
#include "engine/UiPlugin.hpp"

namespace engine
{

struct PointCloudPanel
{
	void build(entt::handle window)
	{
		ImGui::Begin("Point Cloud Settings");

		const auto* renderedBy = window.try_get<InverseRelation<RendersTo>>();
		if (!renderedBy)
		{
			ImGui::TextUnformatted("No cameras render to this window.");
			ImGui::End();
			return;
		}

		entt::registry& registry = *window.registry();

		uint32_t visible = 0;
		for (const entt::entity camera : renderedBy->sources)
		{
			if (const auto* count = registry.try_get<VisiblePointCount>(camera))
			{
				visible += *count;
			}
		}
		ImGui::Text("Visible points: %u", visible);

		// Per-camera point-cloud settings. Edited in place; extract::copy picks
		// the new value up on the next frame's extract into the render world.
		int cameraIndex = 0;
		for (const entt::entity camera : renderedBy->sources)
		{
			auto* settings = registry.try_get<PointCloudSettings>(camera);
			if (!settings)
			{
				continue;
			}

			ImGui::PushID(cameraIndex++);
			if (ImGui::CollapsingHeader("Camera", ImGuiTreeNodeFlags_DefaultOpen))
			{
				const char* shapes[] = { "Square", "Disk" };
				int shape = static_cast<int>(settings->kernel.shape);
				if (ImGui::Combo("Kernel shape", &shape,
					shapes, IM_ARRAYSIZE(shapes)))
				{
					settings->kernel.shape =
						static_cast<PointKernelShape>(shape);
				}

				ImGui::DragFloat("Point size", &settings->kernel.size,
					0.001f, 0.0f, 1.0f, "%.4f");
				ImGui::DragFloat("Distance growth",
					&settings->kernel.distanceSizeGrowth,
					0.0001f, 0.0f, 1.0f, "%.4f");

				bool isInterpolating = settings->interpolation.has_value();
				if (ImGui::Checkbox("Surface interpolation", &isInterpolating))
				{
					if (isInterpolating)
					{
						settings->interpolation = SurfaceInterpolation{};
					}
					else
					{
						settings->interpolation.reset();
					}
				}

				if (settings->interpolation)
				{
					ImGui::DragFloat("Depth threshold",
						&settings->interpolation->depthThreshold,
						0.001f, 0.0f, 1.0f, "%.4f");
					ImGui::DragFloat("Falloff",
						&settings->interpolation->falloff,
						0.1f, 0.0f, 100.0f, "%.2f");
				}
			}
			ImGui::PopID();
		}

		ImGui::End();
	}
};

} // namespace engine