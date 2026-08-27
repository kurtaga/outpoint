#include "ui/EntitiesWindow.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include <imgui.h>

#include "engine/CameraPlugin.hpp"        // Camera, ActiveCamera
#include "engine/WindowPlugin.hpp"        // Window
#include "engine/PointCloudPlugin.hpp"    // PointCloud
#include "engine/GaussianSplatPlugin.hpp" // GaussianSplat
#include "engine/VisibilityPlugin.hpp"    // Hidden
#include "engine/HierarchyPlugin.hpp"     // ChildOf
#include "engine/Relation.hpp"            // Relation, InverseRelation
#include "tiles3d/TilesPlugin.hpp"        // Tileset
#include "ui/UiPlugin.hpp"                // Selection
#include "ui/detail/IconsLucide.hpp"
#include "ui/DockingPlugin.hpp" // Dockspace

namespace ui
{

namespace // anonymous
{

struct EntityKind
{
	const char* icon;
	const char* name;
	bool hideable;    // visibility (eye) toggle applies
	bool activatable; // active (tick) toggle applies — cameras
	int order;        // top-level sort order (lower sorts higher up)
};

// Classify an entity by the marker component it carries.
EntityKind entity_kind(const entt::registry& registry, entt::entity entity)
{
	if (registry.all_of<engine::Window>(entity))
	{
		return { ICON_LC_APP_WINDOW, "Window", false, false, 0 };
	}
	if (registry.all_of<engine::Camera>(entity))
	{
		return { ICON_LC_VIDEO, "Camera", false, true, 1 };
	}
	if (registry.all_of<tiles3d::Tileset>(entity))
	{
		return { ICON_LC_BOXES, "Tileset", true, false, 2 };
	}
	if (registry.all_of<tiles3d::Tile>(entity))
	{
		return { ICON_LC_BOX, "Tile", true, false, 2 };
	}
	if (registry.all_of<engine::PointCloud>(entity))
	{
		return { ICON_LC_GRIP, "Point Cloud", true, false, 3 };
	}
	if (registry.all_of<engine::GaussianSplat>(entity))
	{
		return { ICON_LC_SPARKLES, "Gaussian Splat", true, false, 4 };
	}

	return { ICON_LC_BOX, "Entity", true, false, 5 };
}

// Compact count, e.g. 8000 -> "8.0K", 1500000 -> "1.5M".
std::string humanize_count(std::uint64_t n)
{
	char buffer[32];
	if (n >= 1'000'000)
	{
		std::snprintf(buffer, sizeof(buffer), "%.1fM", double(n) / 1'000'000.0);
	}
	else if (n >= 1'000)
	{
		std::snprintf(buffer, sizeof(buffer), "%.1fK", double(n) / 1'000.0);
	}
	else
	{
		std::snprintf(buffer, sizeof(buffer), "%llu",
			static_cast<unsigned long long>(n));
	}
	return buffer;
}

// Optional per-entity detail shown in a dimmed column (counts, viewport, ...).
std::string entity_detail(const entt::registry& registry, entt::entity entity)
{
	if (const engine::Window* window = registry.try_get<engine::Window>(entity))
	{
		return std::to_string(window->platform.width()) + "×" +
			std::to_string(window->platform.height()) + " px";
	}
	if (const engine::Camera* camera = registry.try_get<engine::Camera>(entity))
	{
		return std::to_string(camera->pixelViewport.width) + "×" +
			std::to_string(camera->pixelViewport.height) + " px";
	}
	if (const tiles3d::Tile* tile = registry.try_get<tiles3d::Tile>(entity))
	{
		// Metres of error introduced by not rendering this tile, so it shrinks
		// with refinement and reaches zero at a leaf.
		char buffer[32];
		std::snprintf(buffer, sizeof(buffer), "%.1f m error",
			tile->geometricError);

		return buffer;
	}
	if (const engine::PointCloud* pointCloud =
		registry.try_get<engine::PointCloud>(entity))
	{
		return humanize_count(pointCloud->count) + " points";
	}
	if (const engine::GaussianSplat* gaussianSplat =
		registry.try_get<engine::GaussianSplat>(entity))
	{
		return humanize_count(gaussianSplat->count) + " splats";
	}

	return {};
}

// Borderless icon toggle: shows the icon when `on`; when off it shows nothing
// (no grayed/crossed icon) but keeps a same-sized clickable area so it can be
// toggled back on. Returns true when clicked.
bool icon_toggle(const char* id, bool on, const char* icon)
{
	if (on)
	{
		// No background in any state: no hover/active effect on the icon.
		ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0));
		ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0, 0, 0));
		const bool clicked = ImGui::SmallButton(icon);
		ImGui::PopStyleColor(3);
		return clicked;
	}

	const ImVec2 size(
		ImGui::CalcTextSize(icon).x + ImGui::GetStyle().FramePadding.x * 2.0f,
		ImGui::GetTextLineHeight());
	return ImGui::InvisibleButton(id, size);
}

// Render one entity row and recurse into its ChildOf children.
void render_entity_row(entt::registry& registry, entt::entity entity,
	Selection& selection)
{
	const EntityKind kind = entity_kind(registry, entity);
	const std::string detail = entity_detail(registry, entity);

	const auto* inverse =
		registry.try_get<engine::InverseRelation<engine::ChildOf>>(entity);
	const bool hasChildren = inverse != nullptr && !inverse->sources.empty();

	ImGui::PushID(static_cast<int>(entt::to_integral(entity)));
	ImGui::TableNextRow();

	// Whole-row selection highlight (spans every column).
	if (selection.entity == entity)
	{
		ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0,
			ImGui::GetColorU32(ImGuiCol_Header));
	}

	// Name column: a tree node holding the icon + name.
	ImGui::TableNextColumn();
	ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAllColumns |
		ImGuiTreeNodeFlags_AllowOverlap | ImGuiTreeNodeFlags_OpenOnArrow |
		ImGuiTreeNodeFlags_OpenOnDoubleClick;
	if (!hasChildren)
	{
		flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
	}
	const std::string label = std::string(kind.icon) + "  " + kind.name;
	const bool open = ImGui::TreeNodeEx(label.c_str(), flags);
	if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen())
	{
		selection.entity = entity;
	}

	// Detail column (counts, viewport): right-aligned, muted.
	ImGui::TableNextColumn();
	if (!detail.empty())
	{
		const float offset = ImGui::GetContentRegionAvail().x -
			ImGui::CalcTextSize(detail.c_str()).x;
		if (offset > 0.0f)
		{
			ImGui::SetCursorPosX(ImGui::GetCursorPosX() + offset);
		}
		ImGui::TextDisabled("%s", detail.c_str());
	}

	// Action column: eye (visibility) for content, tick (active) for cameras.
	// The off state shows no icon, only a clickable area.
	ImGui::TableNextColumn();
	if (kind.hideable)
	{
		const bool hidden = registry.all_of<engine::IsHidden>(entity);
		if (icon_toggle("##vis", !hidden, ICON_LC_EYE))
		{
			if (hidden)
			{
				registry.remove<engine::IsHidden>(entity);
			}
			else
			{
				registry.emplace<engine::IsHidden>(entity);
			}
		}
	}
	else if (kind.activatable)
	{
		const bool active = registry.all_of<engine::ActiveCamera>(entity);
		if (icon_toggle("##active", active, ICON_LC_CHECK))
		{
			if (active)
			{
				registry.remove<engine::ActiveCamera>(entity);
			}
			else
			{
				registry.emplace<engine::ActiveCamera>(entity);
			}
		}
	}

	if (open && hasChildren)
	{
		for (const entt::entity child : inverse->sources)
		{
			render_entity_row(registry, child, selection);
		}
		ImGui::TreePop();
	}

	ImGui::PopID();
}

} // anonymous namespace

void EntitiesWindow::build(entt::registry& registry, entt::entity window)
{
	if (const Dockspace* dockspace = registry.try_get<Dockspace>(window))
	{
		ImGui::SetNextWindowDockID(dockspace->id, ImGuiCond_FirstUseEver);
	}

	// Full-bleed rows: drop the window padding so the row background spans
	// edge to edge.
	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	const bool open = ImGui::Begin(ICON_LC_LIST_TREE " Entities", &isOpen);
	ImGui::PopStyleVar();

	if (open)
	{
		constexpr ImGuiTableFlags tableFlags =
			ImGuiTableFlags_RowBg | ImGuiTableFlags_NoBordersInBody;

		// Roomier rows.
		ImGui::PushStyleVar(ImGuiStyleVar_CellPadding, ImVec2(8.0f, 6.0f));

		// Columns: [name/tree (stretch)] [detail] [action].
		if (ImGui::BeginTable("entities", 3, tableFlags))
		{
			// Name keeps priority; detail is a low-weight stretch so it's the
			// first to shrink/clip when the panel narrows.
			ImGui::TableSetupColumn("name",
				ImGuiTableColumnFlags_WidthStretch, 1.0f);
			ImGui::TableSetupColumn("detail",
				ImGuiTableColumnFlags_WidthStretch, 0.4f);
			ImGui::TableSetupColumn("action", ImGuiTableColumnFlags_WidthFixed);

			// Collect roots (no ChildOf parent), then order by kind so
			// Windows/Cameras sit above Tilesets etc. Children are reached
			// via ChildOf recursion inside render_entity_row.
			std::vector<entt::entity> roots;
			for (const entt::entity entity : registry.storage<entt::entity>())
			{
				if (!registry.all_of<engine::Relation<engine::ChildOf>>(entity))
				{
					roots.push_back(entity);
				}
			}
			std::stable_sort(roots.begin(), roots.end(),
				[&](entt::entity a, entt::entity b)
				{
					return entity_kind(registry, a).order <
						entity_kind(registry, b).order;
				});

			Selection& selection = registry.ctx().get<Selection>();
			for (const entt::entity entity : roots)
			{
				render_entity_row(registry, entity, selection);
			}

			ImGui::EndTable();
		}

		ImGui::PopStyleVar();
	}

	ImGui::End();
}

} // namespace ui
