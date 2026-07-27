#pragma once

#include <optional>
#include <string>

#include <entt/entt.hpp>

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

struct UiBuildEvent
{
	entt::handle window;
};

namespace systems
{

void build_ui(entt::registry& registry);

} // namespace systems

struct UiPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);

	void finish(Engine& engine);
};

} // namespace engine