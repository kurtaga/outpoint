#pragma once

#include "platform/Window.hpp"
#include "engine/Engine.hpp"

namespace engine
{

struct WindowResizeEvent
{
	uint32_t width = 0;
	uint32_t height = 0;
};

struct WindowFocusEvent
{
	bool focus = true;
};

struct WindowCloseEvent
{
};

// TODO: multi window support. Windows should be entities in main world
// and then extracted to render world.
struct WindowPlugin
{
	platform::WindowDesc windowDesc;

	void build(Engine& engine)
	{
		// Window lives in main world as it handles input.
		auto& window =
			engine.mainWorld.ctx().emplace<platform::Window>(windowDesc);

		// Bridge window callbacks to dispatcher.
		window.setEvents({
			.onResize = [&engine](uint32_t width, uint32_t height)
			{
				engine.dispatcher.enqueue<WindowResizeEvent>(width, height);
			},
			.onFocus = [&engine](bool focus)
			{
				engine.dispatcher.enqueue<WindowFocusEvent>(focus);
			},
			.onClose = [&engine]()
			{
				engine.dispatcher.enqueue<WindowCloseEvent>();
			}
		});
	}
};

} // namespace engine
