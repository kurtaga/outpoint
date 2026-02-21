#pragma once

#include <vector>
#include <cassert>

#include "platform/Window.hpp"
#include "engine/Engine.hpp"

namespace engine
{

struct WindowResizeEvent
{
	entt::entity entity = entt::null;

	uint32_t width = 0;
	uint32_t height = 0;
};

struct WindowFocusEvent
{
	entt::entity entity = entt::null;

	bool isFocus = true;
};

struct WindowCloseEvent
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

struct WindowMouseMoveEvent
{
	entt::entity entity = entt::null;

	double x = 0;
	double y = 0;
};

struct WindowScrollEvent
{
	entt::entity entity;

	double dx = 0;
	double dy = 0;
};

struct Window
{
	static constexpr bool in_place_delete = true;

	platform::Window instance;
};

struct WindowDesc
{
	static void on_construct(entt::registry& registry,
		const entt::entity entity)
	{
		const WindowDesc& desc = registry.get<WindowDesc>(entity);

		Window& window = registry.emplace<Window>(entity, Window{
			.instance = platform::Window{ { desc.width, desc.height,
				desc.title, desc.resizable } } 
			});
	}

	uint32_t width = 1280;
	uint32_t height = 720;

	std::string title = "";

	bool resizable = true;
};

struct PrimaryWindow
{
};

namespace // anonymous
{

void flush_platform_events(World& main)
{
    auto& registry = main.registry();
    auto& dispatcher = main.dispatcher();

    auto view = registry.view<Window>();

    for (auto [entity, window] : view.each())
    {
        for (const auto& event : window.instance.events())
        {
            if (auto* resizeEvent =
				std::get_if<platform::ResizeEvent>(&event))
            {
                dispatcher.enqueue<WindowResizeEvent>({ entity,
					resizeEvent->width, resizeEvent->height });
            }
            else if (auto* focusEvent =
				std::get_if<platform::FocusEvent>(&event))
            {
                dispatcher.enqueue<WindowFocusEvent>({ entity,
					focusEvent->focused });
            }
            else if (auto* closeEvent =
				std::get_if<platform::CloseEvent>(&event))
            {
                dispatcher.enqueue<WindowCloseEvent>({ entity });
            }
			else if (auto* keyEvent =
				std::get_if<platform::KeyEvent>(&event))
			{
				dispatcher.enqueue<WindowKeyEvent>({ entity,
					keyEvent->key, keyEvent->action });
			}
			else if (auto* buttonEvent =
				std::get_if<platform::MouseButtonEvent>(&event))
			{
				dispatcher.enqueue<WindowMouseButtonEvent>({ entity,
					buttonEvent->mouseButton, buttonEvent->action });
			}
			else if (auto* moveEvent =
				std::get_if<platform::MouseMoveEvent>(&event))
			{
				dispatcher.enqueue<WindowMouseMoveEvent>({ entity,
					moveEvent->x, moveEvent->y });
			}
			else if (auto* scrollEvent =
				std::get_if<platform::ScrollEvent>(&event))
			{
				dispatcher.enqueue<WindowScrollEvent>({ entity,
					scrollEvent->dx, scrollEvent->dy });
			}
        }

		window.instance.clearEvents();
    }
}

void on_window_close(entt::registry& registry, const WindowCloseEvent& event)
{
	if (registry.valid(event.entity))
	{
		registry.destroy(event.entity);
	}
}

} // anonymous namespace

struct WindowPlugin
{
	void require(Engine& engine)
	{
		assert(engine.hasPlugin<GlfwPlugin>() &&
			"WindowPlugin requires GlfwPlugin");
	}

	void build(Engine& engine)
	{
		World& main = engine.main();
		auto& registry = main.registry();

		main.dispatcher().sink<WindowCloseEvent>()
			.connect<&on_window_close>(registry);

		engine.scheduler().addSystem<Stage::Input>([&main]()
			{
				flush_platform_events(main);
			});

		engine.scheduler().addSystem<Stage::Cleanup>([&engine, &main]()
			{
				main.dispatcher().update<WindowCloseEvent>();

				if (main.registry().view<PrimaryWindow>().empty())
				{
					engine.requestShutdown();
				}
			});
	}
};

} // namespace engine
