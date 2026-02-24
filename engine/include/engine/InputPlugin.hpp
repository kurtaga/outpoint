#pragma once

#include "core/Assert.hpp"
#include "engine/ButtonState.hpp"
#include "engine/Engine.hpp"
#include "engine/WindowPlugin.hpp"

namespace engine
{

using KeyButtonState = ButtonState<platform::Key, platform::KeyCount>;

using MouseButtonState =
    ButtonState<platform::MouseButton, platform::MouseButtonCount>;

struct MouseMotion
{
	double x = 0;
	double y = 0;
	double deltaX = 0;
	double deltaY = 0;

	void clear()
	{
		deltaX = 0;
		deltaY = 0;
	}
};

struct MouseScroll
{
	double deltaX = 0;
	double deltaY = 0;

	void clear()
	{
		deltaX = 0;
		deltaY = 0;
	}
};

namespace // anonymous
{

void on_key(KeyButtonState& keyButtonState, const WindowKeyEvent& event)
{
	if (event.action == platform::Action::Press)
	{
		keyButtonState.press(event.key);
	}
	else if (event.action == platform::Action::Release)
	{
		keyButtonState.release(event.key);
	}
}

void on_mouse_button(MouseButtonState& mouseButtonState,
	const WindowMouseButtonEvent& event)
{
	if (event.action == platform::Action::Press)
	{
		mouseButtonState.press(event.button);
	}
	else if (event.action == platform::Action::Release)
	{
		mouseButtonState.release(event.button);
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

void clear_input_state(KeyButtonState& keys, MouseButtonState& buttons,
	MouseMotion& motion, MouseScroll& scroll)
{
	keys.clear();
	buttons.clear();
	motion.clear();
	scroll.clear();
}

} // anonymous namespace

struct InputPlugin
{
	void require(Engine& engine)
	{
		OP_CHECK(engine.hasPlugin<WindowPlugin>() &&
			"InputPlugin requires WindowPlugin");
	}

	void build(Engine& engine)
	{
		auto& main = engine.world<Main>();
		auto& registry = main.registry();

		auto& keyButtonState = registry.ctx().emplace<KeyButtonState>();
		auto& mouseButtonState = registry.ctx().emplace<MouseButtonState>();
		auto& mouseMotion = registry.ctx().emplace<MouseMotion>();
		auto& mouseScroll = registry.ctx().emplace<MouseScroll>();

		auto& dispatcher = registry.ctx().get<entt::dispatcher>();
		dispatcher.sink<WindowKeyEvent>()
			.connect<&on_key>(keyButtonState);
		dispatcher.sink<WindowMouseButtonEvent>()
			.connect<&on_mouse_button>(mouseButtonState);
		dispatcher.sink<WindowMouseMoveEvent>()
			.connect<&on_mouse_move>(mouseMotion);
		dispatcher.sink<WindowScrollEvent>()
			.connect<&on_mouse_scroll>(mouseScroll);

		main.schedule<Input>().addSystem<&dispatch_input_events>();
		main.schedule<First>().addSystem<&clear_input_state>();
	}
};

} // namespace engine