#include "engine/InputPlugin.hpp"

#include "core/Assert.hpp"
#include "../../core/include/core/ButtonState.hpp"
#include "engine/Engine.hpp"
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
}

void on_mouse_move(MouseMotion& mouseMotion,
	const WindowMouseMoveEvent& event)
{
	mouseMotion.deltaX += event.x - mouseMotion.x;
	mouseMotion.deltaY += event.y - mouseMotion.y;
	mouseMotion.x = event.x;
	mouseMotion.y = event.y;
}

void on_mouse_scroll(MouseScroll& mouseScroll,
	const WindowScrollEvent& event)
{
	mouseScroll.deltaX += event.dx;
	mouseScroll.deltaY += event.dy;
}

void dispatch_input_events(entt::dispatcher& dispatcher)
{
	dispatcher.update<WindowKeyEvent>();
	dispatcher.update<WindowMouseButtonEvent>();
	dispatcher.update<WindowMouseMoveEvent>();
	dispatcher.update<WindowScrollEvent>();
}

void clear_input_state(KeyState& keys, MouseButtonState& mouseButtons,
	MouseMotion& mouseMotion, MouseScroll& mouseScroll)
{
	keys.clear();
	mouseButtons.clear();
	mouseMotion.clear();
	mouseScroll.clear();
}

} // anonymous namespace

void InputPlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<WindowPlugin>() &&
		"InputPlugin requires WindowPlugin");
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
	dispatcher.sink<WindowMouseMoveEvent>()
		.connect<&on_mouse_move>(mouseMotion);
	dispatcher.sink<WindowScrollEvent>()
		.connect<&on_mouse_scroll>(mouseScroll);

	engine.addSystem<Main, Input, &dispatch_input_events>();
	engine.addSystem<Main, First, &clear_input_state>();
}

} // namespace engine