#pragma once

#include <memory>
#include <optional>
#include <string>
#include <type_traits>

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

template<typename T>
concept Panel = requires(T& panel, entt::handle window)
{
	{ panel.build(window) };
};

template<Panel P>
void build_panels(entt::registry& registry)
{
	// NOTE: iterate by entity rather than via .each().
	// A stateless panel is an empty component, which entt omits
	// from .each() as an optimization.
	auto view = registry.view<WindowOverlay, P>();
	for (const entt::entity entity : view)
	{
		ui::Overlay& overlay = *view.template get<WindowOverlay>(entity).overlay;

		if (!overlay.isConfigured())
		{
			continue;
		}

		overlay.makeCurrentContext();

		const entt::handle window{ registry, entity };

		// A stateless panel is an empty component.
		// entt stores no instance of it.
		// So build a throwaway.
		if constexpr (std::is_empty_v<P>)
		{
			P{}.build(window);
		}
		else
		{
			registry.get<P>(entity).build(window);
		}
	}
}

struct ImGuiDemoPanel
{
	void build(entt::handle window)
	{
		ImGui::ShowDemoWindow();
	}
};

namespace panels
{

template<Panel P>
void add(Engine& engine)
{
	// OP_ADD_SYSTEM macro stringify wouldn't resolve template type,
	// so do not use the macro, do it manually.
	engine.addSystem<Main, PostUpdate>(&build_panels<P>)
		.template in<UiBuildSet>().label(std::string(type::label<P>()));
}

} // namespace panels

struct UiPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);

	void finish(Engine& engine);
};

} // namespace engine