#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

#include <entt/entt.hpp>
#include <imgui.h>

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/Type.hpp"
#include "ui/Overlay.hpp"

namespace engine
{

class Engine;

struct UiSettings
{
	std::optional<std::string> fontUri;

	static void on_construct(entt::registry& registry,
		entt::entity entity);

	static void on_destroy(entt::registry& registry,
		entt::entity entity);
};

// Input consumers (e.g. CameraControllerPlugin) read this component
// to determine whether to skip reacting to input
// if the user is interacting with UI.
struct UiInputCapture
{
	bool wantsMouse = false;
	bool wantsKeyboard = false;
};

struct WindowOverlay
{
	std::shared_ptr<ui::Overlay> overlay;
};

struct UiBuildSet {};

template<typename Type>
concept Panel = requires(Type& panel, entt::registry& registry, entt::entity window)
{
	{ panel.build(registry, window) };
};

template<Panel PanelType>
void build_panels(entt::registry& registry)
{
	// NOTE: iterate by entity, not via .each() as a stateless component
	// is not stored by entt as an optimization (ETO).
	// Iterating by entity works whether PanelType is empty or carries state.
	for (const entt::entity entity : registry.view<WindowOverlay, PanelType>())
	{
		WindowOverlay& windowOverlay = registry.get<WindowOverlay>(entity);

		if (!windowOverlay.overlay->isConfigured())
		{
			continue;
		}

		windowOverlay.overlay->makeCurrentContext();

		if constexpr (std::is_empty_v<PanelType>)
		{
			// Empty component is not stored by entt (ETO),
			// so build a throwaway PanelType{}.
			PanelType{}.build(registry, entity);
		}
		else
		{
			registry.get<PanelType>(entity).build(registry, entity);
		}
	}
}

struct ImGuiDemoPanel
{
	void build(entt::registry& registry, entt::entity window)
	{
		ImGui::ShowDemoWindow();
	}
};

// Shared layout metrics for the editor chrome (floating rounded cards with a
// gutter between them and the window edges, à la Blender).
inline constexpr float UI_MARGIN = 8.0f;       // gap to the window edges
inline constexpr float UI_GAP = 8.0f;          // gap between the bars
inline constexpr float UI_ROUNDING = 8.0f;     // corner radius
inline constexpr float TOP_BAR_HEIGHT = 40.0f; // taller than a stock menu bar

// A fixed properties sidebar pinned to the right edge (convention: structure
// left, properties right). Not movable/floating. Users fill `widgets` with
// content callbacks; each draws directly into the sidebar (no window of its
// own), so panels stack as sections.
struct Sidebar
{
	using Widget = std::function<void(entt::registry&, entt::entity)>;

	float width = 340.0f;
	std::vector<Widget> widgets;

	void build(entt::registry& registry, entt::entity window)
	{
		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		const float top =
			viewport->WorkPos.y + UI_MARGIN + TOP_BAR_HEIGHT + UI_GAP;
		const float bottom =
			viewport->WorkPos.y + viewport->WorkSize.y - UI_MARGIN;
		ImGui::SetNextWindowPos(ImVec2(
			viewport->WorkPos.x + viewport->WorkSize.x - UI_MARGIN - width, top));
		ImGui::SetNextWindowSize(ImVec2(width, bottom - top));

		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, UI_ROUNDING);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(14.0f, 12.0f));

		ImGui::Begin("Sidebar", nullptr,
			ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize |
			ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoTitleBar |
			ImGuiWindowFlags_NoBringToFrontOnFocus);

		for (const Widget& widget : widgets)
		{
			if (widget)
			{
				widget(registry, window);
			}
		}

		ImGui::End();

		ImGui::PopStyleVar(3);
	}
};

// A generic application menu bar pinned to the top of the window. Items are
// placeholders for now; wire actions to them as the engine grows.
struct MenuBar
{
	void build(entt::registry& registry, entt::entity window)
	{
		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(ImVec2(
			viewport->WorkPos.x + UI_MARGIN, viewport->WorkPos.y + UI_MARGIN));
		ImGui::SetNextWindowSize(ImVec2(
			viewport->WorkSize.x - 2.0f * UI_MARGIN, 0.0f)); // height fits the bar

		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, UI_ROUNDING);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		// FramePadding.y sized so the menu bar height lands on TOP_BAR_HEIGHT.
		const float padY = (TOP_BAR_HEIGHT - ImGui::GetFontSize()) * 0.5f;
		ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(12.0f, padY));

		ImGui::Begin("##topbar", nullptr,
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
			ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoScrollbar |
			ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_MenuBar);

		if (ImGui::BeginMenuBar())
		{
			if (ImGui::BeginMenu("File"))
			{
				ImGui::MenuItem("New");
				ImGui::MenuItem("Open");
				ImGui::Separator();
				ImGui::MenuItem("Quit");
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("Edit"))
			{
				ImGui::MenuItem("Undo");
				ImGui::MenuItem("Redo");
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("View"))
			{
				ImGui::MenuItem("Point Cloud");
				ImGui::MenuItem("Demo Window");
				ImGui::EndMenu();
			}

			if (ImGui::BeginMenu("Help"))
			{
				ImGui::MenuItem("About");
				ImGui::EndMenu();
			}

			ImGui::EndMenuBar();
		}

		ImGui::End();

		ImGui::PopStyleVar(4);
	}
};

// TODO: both panels and controllers need to be separately added
// as systems as well.
// This is annoying and users could forget it, so think about different
// solutions, where users only add the component?
// But it is tricky as panels and controllers are functions that execute logic,
// so they are sort of inherently systems.
namespace panels
{

template<Panel PanelType>
void add(Engine& engine)
{
	// OP_ADD_SYSTEM macro stringify wouldn't resolve template type,
	// so do not use the macro, do it manually.
	engine.addSystem<Main, PostUpdate>(&build_panels<PanelType>)
		.template in<UiBuildSet>().label(std::string(type::label<PanelType>()));
}

} // namespace panels

struct UiPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);

	void finish(Engine& engine);
};

} // namespace engine