#include "engine/InputPlugin.hpp"

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/WindowPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void on_key(KeyState& keys, const WindowKeyEvent& event)
{
	if (event.action == platform::Action::Press)
	{
		keys.press(event.key);
	}
	else if (event.action == platform::Action::Release)
	{
		keys.release(event.key);
	}

	OP_LOG_TRACE("action {} on key {}", static_cast<int>(event.action),
		static_cast<int>(event.key));
}

void on_mouse_button(MouseButtonState& mouseButtons,
	const WindowMouseButtonEvent& event)
{
	if (event.action == platform::Action::Press)
	{
		mouseButtons.press(event.button);
	}
	else if (event.action == platform::Action::Release)
	{
		mouseButtons.release(event.button);
	}

	OP_LOG_TRACE("action {} on mouse button {}", static_cast<int>(event.action),
		static_cast<int>(event.button));
}

void on_mouse_move(MouseMotion& mouseMotion,
	const WindowMouseMovedEvent& event)
{
	mouseMotion.deltaX += event.x - mouseMotion.x;
	mouseMotion.deltaY += event.y - mouseMotion.y;
	mouseMotion.x = event.x;
	mouseMotion.y = event.y;
}

void on_mouse_scroll(MouseScroll& mouseScroll,
	const WindowScrolledEvent& event)
{
	mouseScroll.deltaX += event.dx;
	mouseScroll.deltaY += event.dy;

	OP_LOG_TRACE("scroll dx {}, dy {}", event.dx, event.dy);
}

void clear_input_state(entt::registry& registry)
{
	registry.ctx().get<KeyState>().clear();
	registry.ctx().get<MouseButtonState>().clear();
	registry.ctx().get<MouseMotion>().clear();
	registry.ctx().get<MouseScroll>().clear();
}

void dispatch_input_events(entt::registry& registry)
{
	auto& dispatcher = registry.ctx().get<entt::dispatcher>();

	dispatcher.update<WindowKeyEvent>();
	dispatcher.update<WindowMouseButtonEvent>();
	dispatcher.update<WindowMouseMovedEvent>();
	dispatcher.update<WindowScrolledEvent>();
}

} // anonymous namespace

void InputPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(InputPlugin, WindowPlugin);
}

void InputPlugin::build(Engine& engine)
{
	auto& registry = engine.registry<Main>();

	auto& keys = registry.ctx().emplace<KeyState>();
	auto& mouseButtons = registry.ctx().emplace<MouseButtonState>();
	auto& mouseMotion = registry.ctx().emplace<MouseMotion>();
	auto& mouseScroll = registry.ctx().emplace<MouseScroll>();

	auto& dispatcher = registry.ctx().get<entt::dispatcher>();
	dispatcher.sink<WindowKeyEvent>()
		.connect<&on_key>(keys);
	dispatcher.sink<WindowMouseButtonEvent>()
		.connect<&on_mouse_button>(mouseButtons);
	dispatcher.sink<WindowMouseMovedEvent>()
		.connect<&on_mouse_move>(mouseMotion);
	dispatcher.sink<WindowScrolledEvent>()
		.connect<&on_mouse_scroll>(mouseScroll);

	engine.addSystem<Main, PreUpdate>(clear_input_state);
	engine.addSystem<Main, PreUpdate>(dispatch_input_events);
}

} // namespace engine
