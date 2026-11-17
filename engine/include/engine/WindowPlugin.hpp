#pragma once

#include <cstdint>

#include <entt/entt.hpp>

#include "math/Color.hpp"
#include "platform/Window.hpp"

namespace engine
{

class Engine;

struct WindowResizedEvent
{
	entt::entity entity = entt::null;

	std::uint32_t width = 0;
	std::uint32_t height = 0;
};

struct WindowFocusedEvent
{
	entt::entity entity = entt::null;

	bool isFocus = true;
};

struct WindowHoveredEvent
{
	entt::entity entity = entt::null;

	bool isHover = true;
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

	bool isFocused = false;
	bool isHovered = false;
};

// Component tag.
struct PrimaryWindow
{
};

// TODO: rename to ExitPolicy?
// When the engine should stop based on which windows close.
enum class EngineExitPolicy : std::uint8_t
{
	// TODO: currently closing windows causes all sorts of bugs.
	// In general windows closing and engine shutdown state
	// should be worked on.
	PrimaryWindowClosed,
	AllWindowsClosed,
	DontExit,
};

struct WindowDescriptor
{
	std::uint32_t width = 1280;
	std::uint32_t height = 720;

	std::string title = "Outpoint";

	bool isResizable = true;
	// TODO: bool isDecorated = true;

	math::Color clearColor{};

	static void on_construct(entt::registry& registry,
		entt::entity entity);
};

// TODO: most likely remove the primary window idea
// and make all windows equal.
struct WindowPlugin
{
	// Default to default window descriptor.
	// User should set std::nullopt to not spawn a primary window.
	std::optional<WindowDescriptor> primaryWindowDescriptor =
		WindowDescriptor{};

	EngineExitPolicy engineExitPolicy = EngineExitPolicy::AllWindowsClosed;

	void require(Engine& engine);

	void build(Engine& engine);
};

} // namespace engine