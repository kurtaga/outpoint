#include "engine/WindowPlugin.hpp"

#include "core/Assert.hpp"
#include "platform/Window.hpp"
#include "engine/Engine.hpp"
#include "engine/GlfwPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void spawn_primary_window(entt::registry& registry,
	WindowDesc& primaryWindowDesc)
{
	entt::entity entity = registry.create();
	registry.emplace<WindowDesc>(entity, primaryWindowDesc);
	registry.emplace<PrimaryWindow>(entity);
}


void flush_platform_events(entt::dispatcher& dispatcher,
	entt::view<entt::get_t<Window>> view)
{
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

void dispatch_window_close(entt::dispatcher& dispatcher)
{
	dispatcher.update<WindowCloseEvent>();
}

void on_window_close(entt::registry& registry,
	const WindowCloseEvent& event)
{
	if (registry.valid(event.entity))
	{
		registry.destroy(event.entity);
	}
}

void check_primary_window_closed(entt::registry& registry,
	entt::view<entt::get_t<PrimaryWindow>> view)
{
	if (view.size() == 0)
	{
		registry.ctx().get<entt::dispatcher>()
			.enqueue<EngineExitEvent>();
	}
}

} // anonymous namespace

void WindowDesc::on_construct(entt::registry& registry,
	const entt::entity entity)
{
	const WindowDesc& desc = registry.get<WindowDesc>(entity);

	registry.emplace<Window>(entity, Window{
		.instance = platform::Window{ { desc.width, desc.height,
			desc.title, desc.resizable } }
		});
}

void WindowPlugin::require(Engine& engine)
{
	OP_CHECK(engine.hasPlugin<GlfwPlugin>() &&
		"WindowPlugin requires GlfwPlugin");
}

void WindowPlugin::build(Engine& engine)
{
	auto& registry = engine.registry<Main>();

	registry.ctx().get<entt::dispatcher>().sink<WindowCloseEvent>()
		.connect<&on_window_close>(registry);

	engine.addSystem<Main, PreStartup, &spawn_primary_window>();
	engine.addSystem<Main, Input, &flush_platform_events>();
	engine.addSystem<Main, PostUpdate, &dispatch_window_close>();
	engine.addSystem<Main, PostUpdate, &check_primary_window_closed>();
}

} // namespace engine
