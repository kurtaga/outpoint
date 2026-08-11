#include "ui/ComponentsWindow.hpp"

#include <cfloat>
#include <optional>

#include <imgui.h>

#include "engine/CameraPlugin.hpp"          // Camera
#include "engine/EdlPlugin.hpp"             // EdlSettings
#include "engine/PointCloudPlugin.hpp"      // PointCloudSettings, SurfaceInterpolation
#include "engine/GaussianSplatPlugin.hpp"   // GaussianSplatSettings
#include "engine/GlobeCameraController.hpp" // GlobeCameraController
#include "engine/FlyCameraController.hpp"   // FlyCameraController
#include "ui/UiPlugin.hpp"                  // Selection, Fonts
#include "ui/detail/IconsLucide.hpp"
#include "ui/DockingPlugin.hpp" // Dockspace

namespace ui
{

namespace // anonymous
{

// Fixed label column so inputs line up across every tab.
constexpr float labelWidth = 130.0f;

bool begin_properties(const char* id)
{
	if (!ImGui::BeginTable(id, 2))
	{
		return false;
	}
	ImGui::TableSetupColumn("label", ImGuiTableColumnFlags_WidthFixed,
		labelWidth);
	ImGui::TableSetupColumn("value", ImGuiTableColumnFlags_WidthStretch);
	return true;
}

// A property row: muted label on the left, next widget fills the right column.
// Submit exactly one widget (with a "##id" label) after calling this.
void property(const char* label)
{
	ImGui::TableNextRow();
	ImGui::TableNextColumn();
	ImGui::AlignTextToFramePadding();
	ImGui::TextDisabled("%s", label);
	ImGui::TableNextColumn();
	ImGui::SetNextItemWidth(-FLT_MIN);
}

// A tab item whose label is bold but whose content stays regular weight.
bool bold_tab(const char* label, ImFont* bold)
{
	if (bold != nullptr)
	{
		ImGui::PushFont(bold, 0.0f);
	}
	const bool open = ImGui::BeginTabItem(label);
	if (bold != nullptr)
	{
		ImGui::PopFont();
	}
	return open;
}

// One tab per component present on the selected camera.
void camera_components(entt::registry& registry, entt::entity camera,
	ImFont* bold)
{
	if (!ImGui::BeginTabBar("components"))
	{
		return;
	}

	if (engine::EdlSettings* edl =
		registry.try_get<engine::EdlSettings>(camera))
	{
		if (bold_tab(ICON_LC_SUN " EDL", bold))
		{
			if (begin_properties("edl"))
			{
				property("Strength");
				ImGui::SliderFloat("##edl_strength", &edl->strength,
					0.0f, 1000.0f, "%.0f");
				property("Radius (px)");
				ImGui::SliderFloat("##edl_radius", &edl->radiusPixels,
					0.0f, 16.0f, "%.1f");
				ImGui::EndTable();
			}
			ImGui::EndTabItem();
		}
	}

	if (engine::PointCloudSettings* pointCloud =
		registry.try_get<engine::PointCloudSettings>(camera))
	{
		if (bold_tab(ICON_LC_GRIP " Point Cloud", bold))
		{
			if (begin_properties("pointcloud"))
			{
				property("Kernel shape");
				const char* shapes[] = { "Square", "Disk" };
				int shape = static_cast<int>(pointCloud->kernel.shape);
				if (ImGui::Combo("##pc_shape", &shape, shapes,
					IM_ARRAYSIZE(shapes)))
				{
					pointCloud->kernel.shape =
						static_cast<engine::PointKernelShape>(shape);
				}

				property("Kernel size");
				ImGui::DragFloat("##pc_size", &pointCloud->kernel.size,
					0.001f, 0.0f, FLT_MAX, "%.3f");

				property("Distance growth");
				ImGui::DragFloat("##pc_growth",
					&pointCloud->kernel.distanceSizeGrowth,
					0.0001f, 0.0f, FLT_MAX, "%.4f");

				property("Interpolation");
				bool interpolate = pointCloud->interpolation.has_value();
				if (ImGui::Checkbox("##pc_interp", &interpolate))
				{
					pointCloud->interpolation = interpolate
						? std::optional<engine::SurfaceInterpolation>(
							engine::SurfaceInterpolation{})
						: std::nullopt;
				}

				// Interpolation's own settings, only when it is enabled.
				if (pointCloud->interpolation)
				{
					property("Depth threshold");
					ImGui::SliderFloat("##pc_depth",
						&pointCloud->interpolation->depthThreshold,
						0.0f, 1.0f, "%.3f");

					property("Falloff");
					ImGui::SliderFloat("##pc_falloff",
						&pointCloud->interpolation->falloff,
						0.0f, 50.0f, "%.1f");
				}

				ImGui::EndTable();
			}
			ImGui::EndTabItem();
		}
	}

	if (engine::GaussianSplatSettings* gaussian =
		registry.try_get<engine::GaussianSplatSettings>(camera))
	{
		if (bold_tab(ICON_LC_SPARKLES " Gaussian", bold))
		{
			if (begin_properties("gaussian"))
			{
				property("Splat scale");
				ImGui::SliderFloat("##gs_scale", &gaussian->splatScale,
					0.0f, 10.0f, "%.2f");
				ImGui::EndTable();
			}
			ImGui::EndTabItem();
		}
	}

	if (engine::GlobeCameraController* globe =
		registry.try_get<engine::GlobeCameraController>(camera))
	{
		if (bold_tab(ICON_LC_GAMEPAD_2 " Globe Controller", bold))
		{
			if (begin_properties("globe"))
			{
				property("Distance");
				ImGui::DragScalar("##g_dist", ImGuiDataType_Double,
					&globe->distance, 1.0f);
				property("Yaw");
				ImGui::DragFloat("##g_yaw", &globe->yawDeg, 0.5f);
				property("Pitch");
				ImGui::DragFloat("##g_pitch", &globe->pitchDeg, 0.5f);
				property("Zoom sens.");
				ImGui::SliderFloat("##g_zoom", &globe->controls.zoomSensitivity,
					0.0f, 5.0f, "%.2f");
				property("Orbit sens.");
				ImGui::SliderFloat("##g_orbit", &globe->controls.orbitSensitivity,
					0.0f, 5.0f, "%.2f");
				ImGui::EndTable();
			}
			ImGui::EndTabItem();
		}
	}
	else if (engine::FlyCameraController* fly =
		registry.try_get<engine::FlyCameraController>(camera))
	{
		if (bold_tab(ICON_LC_GAMEPAD_2 " Fly Controller", bold))
		{
			if (begin_properties("fly"))
			{
				property("Yaw");
				ImGui::DragFloat("##f_yaw", &fly->yawDeg, 0.5f);
				property("Pitch");
				ImGui::DragFloat("##f_pitch", &fly->pitchDeg, 0.5f);
				property("Move speed");
				ImGui::SliderFloat("##f_speed", &fly->controls.moveSpeed,
					0.0f, 100.0f, "%.1f");
				property("Look sens.");
				ImGui::SliderFloat("##f_look", &fly->controls.lookSensitivity,
					0.0f, 5.0f, "%.2f");
				ImGui::EndTable();
			}
			ImGui::EndTabItem();
		}
	}

	ImGui::EndTabBar();
}

} // anonymous namespace

void ComponentsWindow::build(entt::registry& registry, entt::entity window)
{
	if (const Dockspace* dockspace = registry.try_get<Dockspace>(window))
	{
		ImGui::SetNextWindowDockID(dockspace->id, ImGuiCond_FirstUseEver);
	}

	if (ImGui::Begin(ICON_LC_SLIDERS_HORIZONTAL " Components", &isOpen))
	{
		const entt::entity selected = registry.ctx().get<Selection>().entity;
		const Fonts* fonts = registry.try_get<Fonts>(window);
		ImFont* bold = fonts != nullptr ? fonts->get("bold") : nullptr;

		if (selected == entt::null || !registry.valid(selected))
		{
			ImGui::TextDisabled("Select an entity in the Entities panel.");
		}
		else if (registry.all_of<engine::Camera>(selected))
		{
			camera_components(registry, selected, bold);
		}
		else
		{
			ImGui::TextDisabled("No components to edit for this entity.");
		}
	}
	ImGui::End();
}

} // namespace ui
