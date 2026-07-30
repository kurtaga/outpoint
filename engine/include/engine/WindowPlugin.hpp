#pragma once

#include <cstdint>

#include <entt/entt.hpp>

#include "platform/Window.hpp"
#include "math/Color.hpp"

namespace engine
{

class Engine;

struct WindowResizedEvent
{
	entt::entity entity = entt::null;

	uint32_t width = 0;
	uint32_t height = 0;
};

struct WindowFocusedEvent
{
	entt::entity entity = entt::null;

	bool isFocus = true;
};

struct WindowHoveredEvent
{
	entt::entity entity = entt::null;

	bool hovered = true;
};

struct WindowCloseRequestedEvent
{
	entt::entity entity = entt::null;
};

struct WindowKeyEvent
{
	entt::entity entity = entt::null;

	platform::Key key = platform::Key::Unknown;
	platform::Action action = platform::Action::Unknown;
};

struct WindowMouseButtonEvent
{
	entt::entity entity = entt::null;

	platform::MouseButton button = platform::MouseButton::Unknown;
	platform::Action action = platform::Action::Unknown;
};

struct WindowMouseMovedEvent
{
	entt::entity entity = entt::null;

	double x = 0;
	double y = 0;
};

struct WindowScrolledEvent
{
	entt::entity entity = entt::null;

	double dx = 0;
	double dy = 0;
};

struct Window
{
	static constexpr bool in_place_delete = true;

	platform::Window platform;

	math::Color clearColor{};

#ifdef __EMSCRIPTEN__
	// The canvas is effectively always the focused "window", and Emscripten's
	// GLFW port may not deliver an initial focus event — so default to focused
	// (blur/focus events still update it). Without this the camera controllers,
	// which gate on isFocused, never run on web.
	bool isFocused = true;
#else
	bool isFocused = false;
#endif
	bool isHovered = false;
};

// Component tag.
struct PrimaryWindow
{
};

// TODO: think abut removing this component and users spawn window directly.
struct WindowDescriptor
{
	uint32_t width = 1280;
	uint32_t height = 720;

	std::string title = "Outpoint";

	bool isResizable = true;
	bool isDecorated = true;

	math::Color clearColor{};

	static void on_construct(entt::registry& registry,
		entt::entity entity);
};

struct WindowPlugin
{
	// Default to default window descriptor.
	std::optional<WindowDescriptor> primaryWindowDescriptor =
		WindowDescriptor{};

	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine
