#include "engine/WindowPlugin.hpp"

#include "core/Assert.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/PlatformPlugin.hpp"
#include "platform/Window.hpp"

namespace engine
{

namespace // anonymous
{

void spawn_primary_window(entt::registry& registry)
{
	const auto* descriptor = registry.ctx().find<WindowDescriptor>();
	if (!descriptor)
	{
		return; // headless: no primary window requested
	}

	entt::entity entity = registry.create();
	registry.emplace<WindowDescriptor>(entity, *descriptor);
	registry.emplace<PrimaryWindow>(entity);
}

void flush_platform_events(entt::registry& registry)
{
	auto& dispatcher = registry.ctx().get<entt::dispatcher>();

	for (auto [entity, window] : registry.view<Window>().each())
	{
		for (const auto& event : window.platform.events())
		{
			if (auto* resizeEvent = std::get_if<platform::ResizedEvent>(&event))
			{
				dispatcher.enqueue<WindowResizedEvent>(
					{entity, resizeEvent->width, resizeEvent->height});
			}
			else if (auto* focusEvent =
						 std::get_if<platform::FocusedEvent>(&event))
			{
				window.isFocused = focusEvent->focused;

				dispatcher.enqueue<WindowFocusedEvent>(
					{entity, focusEvent->focused});
			}
			else if (auto* hoverEvent =
						 std::get_if<platform::HoveredEvent>(&event))
			{
				window.isHovered = hoverEvent->hovered;

				dispatcher.enqueue<WindowHoveredEvent>(
					{entity, hoverEvent->hovered});
			}
			else if (auto* closeEvent =
						 std::get_if<platform::CloseRequestedEvent>(&event))
			{
				dispatcher.enqueue<WindowCloseRequestedEvent>({entity});
			}
			else if (auto* keyEvent = std::get_if<platform::KeyEvent>(&event))
			{
				dispatcher.enqueue<WindowKeyEvent>(
					{entity, keyEvent->key, keyEvent->action});
			}
			else if (auto* buttonEvent =
						 std::get_if<platform::MouseButtonEvent>(&event))
			{
				dispatcher.enqueue<WindowMouseButtonEvent>(
					{entity, buttonEvent->mouseButton, buttonEvent->action});
			}
			else if (auto* moveEvent =
						 std::get_if<platform::MouseMovedEvent>(&event))
			{
				dispatcher.enqueue<WindowMouseMovedEvent>(
					{entity, moveEvent->x, moveEvent->y});
			}
			else if (auto* scrollEvent =
						 std::get_if<platform::ScrolledEvent>(&event))
			{
				dispatcher.enqueue<WindowScrolledEvent>(
					{entity, scrollEvent->dx, scrollEvent->dy});
			}
		}

		window.platform.clearEvents();
	}
}

void dispatch_window_close(entt::registry& registry)
{
	registry.ctx().get<entt::dispatcher>().update<WindowCloseRequestedEvent>();
}

void on_window_close(
	entt::registry& registry, const WindowCloseRequestedEvent& event)
{
	if (registry.valid(event.entity))
	{
		registry.destroy(event.entity);
	}
}

void engine_exit_on_primary_window_closed(entt::registry& registry)
{
	if (registry.view<PrimaryWindow>().size() == 0)
	{
		registry.ctx().get<entt::dispatcher>().trigger(
			EngineStopEvent{}); // trigger fires immediately
	}
}

void engine_exit_on_all_windows_closed(entt::registry& registry)
{
	// Window is in_place_delete, so view().size() also counts tombstoned
	// slots; iterate for a genuinely live window instead of comparing size().
	for (const entt::entity window : registry.view<Window>())
	{
		if (registry.valid(window))
		{
			return; // a window is still open
		}
	}

	registry.ctx().get<entt::dispatcher>().trigger(
		EngineStopEvent{}); // trigger fires immediately
}

} // anonymous namespace

void WindowDescriptor::on_construct(
	entt::registry& registry, const entt::entity entity)
{
	const WindowDescriptor& descriptor = registry.get<WindowDescriptor>(entity);

	registry.emplace<Window>(entity,
		Window{
			.platform =
				platform::Window{
					platform::WindowDescriptor{
						descriptor.width,
						descriptor.height,
						descriptor.title,
						descriptor.isResizable,
					},
				},
			.clearColor = descriptor.clearColor,
		});
}

void WindowPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(WindowPlugin, PlatformPlugin);
}

void WindowPlugin::build(Engine& engine)
{
	auto& registry = engine.registry<Main>();

	registry.ctx()
		.get<entt::dispatcher>()
		.sink<WindowCloseRequestedEvent>()
		.connect<&on_window_close>(registry);

	if (primaryWindowDescriptor)
	{
		// A WindowDescriptor in the context tells
		// spawn_primary_window to create a primary window.
		registry.ctx().emplace<WindowDescriptor>(*primaryWindowDescriptor);
	}

	OP_ADD_SYSTEM(Main, Startup, spawn_primary_window);
	OP_ADD_SYSTEM(Main, PreUpdate, flush_platform_events);
	OP_ADD_SYSTEM(Main, PostUpdate, dispatch_window_close);

	switch (engineExitPolicy)
	{
		case EngineExitPolicy::AllWindowsClosed:
			OP_ADD_SYSTEM(Main, PostUpdate, engine_exit_on_all_windows_closed);
			break;
		case EngineExitPolicy::PrimaryWindowClosed:
			OP_ADD_SYSTEM(
				Main, PostUpdate, engine_exit_on_primary_window_closed);
			break;
		case EngineExitPolicy::DontExit:
			break;
	}
}

} // namespace engine
