#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <vector>

#include <imgui.h>
#include <entt/entt.hpp>

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/Type.hpp"
#include "math/Color.hpp"

namespace ui
{

struct BuildSet
{
};

struct DrawSet
{
};

// The currently selected entity, driven by the Outliner and read by the
// Inspector. Lives as a context resource on the main registry.
struct Selection
{
	entt::entity entity = entt::null;
};

template<typename Type>
concept UiWindow = requires(Type& component, entt::registry& registry,
	entt::entity windowEntity)
{
	component.build(registry, windowEntity);
};

template<UiWindow WindowType>
void run_ui_window(entt::registry& registry)
{
	for (auto [windowEntity, imguiContext] :
		registry.view<ImGuiContext*>().each())
	{
		if (!registry.all_of<WindowType>(windowEntity))
		{
			continue;
		}

		ImGui::SetCurrentContext(imguiContext);
		if (!ImGui::GetIO().BackendRendererUserData)
		{
			continue;
		}

		if constexpr (std::is_empty_v<WindowType>)
		{
			WindowType{}.build(registry, windowEntity);
		}
		else
		{
			registry.get<WindowType>(windowEntity).build(registry,
				windowEntity);
		}
	}
}

namespace window
{

template<UiWindow Window>
void build(engine::Engine& engine)
{
	// Template args wouldn't survive OP_ADD_SYSTEM's stringify, so register
	// manually and label with the component's type name.
	engine.addSystem<engine::Main, engine::PreUpdate>(&run_ui_window<Window>)
		.label(std::string(engine::type::label<Window>()))
		.template in<BuildSet>();
}

} // namespace window

// TODO: research more about sharing the font atlas across ImGui contexts.
struct Fonts
{
	std::unordered_map<std::string, ImFont*> imFonts;

	// NOTE: returns nullptr if unknown,
	// so Dear ImGui falls back to the default font.
	[[nodiscard]] ImFont* get(const std::string_view id) const
	{
		const auto it = imFonts.find(std::string(id));

		if (it != imFonts.end())
		{
			return it->second;
		}
		else
		{
			OP_LOG_WARN("Font not found");

			return nullptr;
		}
	}
};

struct FontDescriptor
{
	std::string id; // lookup key for Fonts::get (not a debug label)
	std::string uri;
	float size = 18.0f;
};

struct Palette
{
	math::Color background = math::Color::fromHex(0x0A0A0B);
	math::Color window = math::Color::fromHex(0x111113);
	math::Color input = math::Color::fromHex(0x1D1D21);
	math::Color muted = math::Color::fromHex(0x8A8A92);
	math::Color text = math::Color::fromHex(0xFFFFFF);
};

struct UiSettings
{
	Palette palette{};

	// Default docking layout (an ImGui .ini asset) loaded into each context at
	// startup. Empty = start with no layout. Provided by the app, not the ui
	// module: the default UI is the application's concern.
	std::string defaultLayoutUri;

	// NOTE: first descriptor is the default font.
	std::vector<FontDescriptor> fontDescriptors{
		FontDescriptor{
			.id = "regular",
			.uri = "ui://fonts/Inter_18pt-Medium.ttf",
		},
		{
			.id = "bold",
			.uri = "ui://fonts/Inter_18pt-SemiBold.ttf",
		},
	};
};

struct UiPlugin
{
	void require(engine::Engine& engine);

	void build(engine::Engine& engine);
};

} // namespace ui