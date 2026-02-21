#pragma once

#include <cassert>

#include "engine/ButtonState.hpp"
#include "engine/Engine.hpp"
#include "engine/WindowPlugin.hpp"

#include <iostream>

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

} // anonymous namespace

struct InputPlugin
{
	void require(Engine& engine)
	{
		assert(engine.hasPlugin<WindowPlugin>() &&
			"InputPlugin requires WindowPlugin");
	}

	void build(Engine& engine)
	{
		World& main = engine.main();

		auto& keyButtonState =
			main.registry().ctx().emplace<KeyButtonState>();
		auto& mouseButtonState =
			main.registry().ctx().emplace<MouseButtonState>();
		auto& mouseMotion = main.registry().ctx().emplace<MouseMotion>();
		auto& mouseScroll = main.registry().ctx().emplace<MouseScroll>();

		main.dispatcher().sink<WindowKeyEvent>()
			.connect<&on_key>(keyButtonState);
		main.dispatcher().sink<WindowMouseButtonEvent>()
			.connect<&on_mouse_button>(mouseButtonState);
		main.dispatcher().sink<WindowMouseMoveEvent>()
			.connect<&on_mouse_move>(mouseMotion);
		main.dispatcher().sink<WindowScrollEvent>()
			.connect<&on_mouse_scroll>(mouseScroll);

		engine.scheduler().addSystem<Stage::Input>(
			[&main]()
			{
				main.dispatcher().update<WindowKeyEvent>();
				main.dispatcher().update<WindowMouseButtonEvent>();
				main.dispatcher().update<WindowMouseMoveEvent>();
				main.dispatcher().update<WindowScrollEvent>();
			});

		engine.scheduler().addSystem<Stage::Cleanup>(
			[&keyButtonState, &mouseButtonState,
			 &mouseMotion, &mouseScroll]()
			{
				keyButtonState.clear();
				mouseButtonState.clear();
				mouseMotion.clear();
				mouseScroll.clear();
			});
	}
};

} // namespace engine