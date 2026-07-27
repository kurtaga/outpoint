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
	void build(const UiBuildEvent& event)
	{
		const entt::handle window = event.window;

		uint32_t visible = 0;
		if (const auto* renderedBy =
			window.try_get<InverseRelation<RendersTo>>())
		{
			for (const entt::entity camera : renderedBy->sources)
			{
				if (const auto* count =
					window.registry()->try_get<VisiblePointCount>(camera))
				{
					visible += *count;
				}
			}
		}

		ImGui::Begin("Point cloud");
		ImGui::Text("Points: %u", visible);
		ImGui::End();
	}
};

} // namespace engine