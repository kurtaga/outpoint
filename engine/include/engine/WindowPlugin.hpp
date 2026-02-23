#pragma once

#include "core/Assert.hpp"
#include "platform/Window.hpp"
#include "engine/Engine.hpp"
#include "engine/GlfwPlugin.hpp"
#include "engine/SyncPlugin.hpp"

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

struct WindowHoverEvent
{
	entt::entity entity = entt::null;

	bool hovered = true;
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
	entt::entity entity = entt::null;

	double dx = 0;
	double dy = 0;
};

struct Window
{
	static constexpr bool in_place_delete = true;

	platform::Window instance;

	bool focused = false;
	bool hovered = false;
};

struct WindowDesc
{
	static void on_construct(entt::registry& registry,
		const entt::entity entity)
	{
		const WindowDesc& desc = registry.get<WindowDesc>(entity);

		registry.emplace<Sync>(entity);

		registry.emplace<Window>(entity, Window{
			.instance = platform::Window{ { desc.width, desc.height,
				desc.title, desc.resizable } } 
			});
	}

	uint32_t width = 1280;
	uint32_t height = 720;

	std::string title = "Outpoint";

	bool resizable = true;
};

struct PrimaryWindow
{
};

namespace // anonymous
{

void create_primary_window(entt::registry& registry, const WindowDesc& desc)
{
	entt::entity entity = registry.create();
	registry.emplace<WindowDesc>(entity, desc);
	registry.emplace<PrimaryWindow>(entity);
}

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
				window.focused = focusEvent->focused;

                dispatcher.enqueue<WindowFocusEvent>({ entity,
					focusEvent->focused });
            }
			else if (auto* hoverEvent =
				std::get_if<platform::HoverEvent>(&event))
			{
				window.hovered = hoverEvent->hovered;

				dispatcher.enqueue<WindowHoverEvent>({ entity,
					hoverEvent->hovered });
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
	WindowDesc primaryWindowDesc;

	void require(Engine& engine)
	{
		OP_CHECK(engine.hasPlugin<GlfwPlugin>() &&
			"WindowPlugin requires GlfwPlugin");

		OP_CHECK(engine.hasPlugin<SyncPlugin>() &&
			"WindowPlugin requires SyncPlugin");
	}

	void build(Engine& engine)
	{
		World& main = engine.main();
		auto& registry = main.registry();

		// TODO: understand better why local copy is necessary
		// and why we need to take a copy to it in the lambda capture.
		WindowDesc primaryDesc = primaryWindowDesc;

		engine.scheduler().addSystem<Stage::Startup>(
			[&registry, primaryDesc]()
			{
				create_primary_window(registry, primaryDesc);
			});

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
