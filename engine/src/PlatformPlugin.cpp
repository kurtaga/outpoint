#include "engine/PlatformPlugin.hpp"

#include "platform/Glfw.hpp"
#include "platform/FileDialog.hpp"
#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"

namespace engine
{

namespace // anonymous
{

void poll_glfw_events(entt::registry& registry)
{
	platform::glfw::poll_events();
}

void dispatch_file_dialog_open_event(entt::registry& registry)
{
	auto& dispatcher = registry.ctx().get<entt::dispatcher>();
	dispatcher.update<FileDialogOpenEvent>();
	dispatcher.update<FileSelectedEvent>();
}

void on_file_dialog_open(entt::registry& registry, const FileDialogOpenEvent& event)
{
	auto& dispatcher = registry.ctx().get<entt::dispatcher>();

	registry.ctx().get<platform::FileDialog>().open(
		std::span{ &event.filter, 1 },
		[&dispatcher](std::filesystem::path path)
		{
			dispatcher.enqueue(FileSelectedEvent{ { std::move(path) } });
		});
}

} // anonymous namespace

void PlatformPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(PlatformPlugin, MainPlugin);
}

void PlatformPlugin::build(Engine& engine)
{
	engine.registry<Main>().ctx().emplace<platform::FileDialog>();

	engine.registry<Main>().ctx().get<entt::dispatcher>()
		.sink<FileDialogOpenEvent>().connect<&on_file_dialog_open>(
			engine.registry<Main>());

	OP_ADD_SYSTEM(Main, PreUpdate, poll_glfw_events);
	OP_ADD_SYSTEM(Main, PostUpdate, dispatch_file_dialog_open_event);
}

} // namespace engine