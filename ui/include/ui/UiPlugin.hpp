#pragma once

#include <functional>
#include <string>

#include <entt/entt.hpp>

namespace engine
{
class Engine;
}

namespace ui
{

// Per-window UI config. Fonts default to the ui module's own assets (ui://);
// override per window if needed.
struct UiSettings
{
	std::string fontUri = "ui://fonts/Inter_18pt-Regular.ttf";
	std::string boldFontUri = "ui://fonts/Inter_18pt-Bold.ttf";
	std::string semiBoldFontUri = "ui://fonts/Inter_18pt-SemiBold.ttf";
	std::string iconFontUri = "ui://fonts/lucide.ttf";
};

// Marker for a camera whose rendered scene is shown as an image in the UI.
struct UiPresent
{
};

// A registered UI panel. Create one (typically in app/feature setup) and the
// UiPlugin draws it into the sidebar each frame. The title carries the tab's
// "icon  label###id"; draw() receives the main registry so it can read/edit
// state. Panels are supplied by the app — the ui module never hardcodes them.
struct Panel
{
	std::string title;
	std::function<void(entt::registry&)> draw;
	// Called once when the panel is closed (its close button), e.g. to release
	// state tied to it. Optional.
	std::function<void(entt::registry&)> onClose;
	bool open = true;
};

struct UiPlugin
{
	void require(engine::Engine& engine);

	void build(engine::Engine& engine);

	void finish(engine::Engine& engine);
};

} // namespace ui