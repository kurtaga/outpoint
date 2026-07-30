#include "ui/UiPlugin.hpp"

#include <entt/entt.hpp>
#include <imgui.h>
#include <imgui_internal.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_wgpu.h>
#include <webgpu/webgpu_cpp.h>

#include "engine/Engine.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/SurfacePlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/FileSystemPlugin.hpp"
#include "graphics/Device.hpp"
#include "platform/Window.hpp"
#include "math/Color.hpp"
#include "core/Assets.hpp"
#include "core/BytesLoader.hpp"
#include "core/FileSystem.hpp"

#include "ui/Palette.hpp"
#include "ui/detail/IconsLucide.h"

namespace ui
{

namespace // anonymous
{

constexpr float SIDEBAR_WIDTH = 300.0f;
constexpr float PADDING = 6.0f;   // gap between panels (and to the menu bar)
constexpr float ROUNDING = 12.0f;  // panel corner radius
constexpr float FONT_SIZE = 16.0f; // UI font size in pixels
constexpr float ICON_SIZE = 13.0f; // icon glyphs, a little smaller than text
constexpr float MENU_BAR_PADDING_Y = 12.0f; // taller menu bar (height = font + 2*this)

ImVec4 to_imvec4(const math::Color& color)
{
	return ImVec4(color.r, color.g, color.b, color.a);
}

// Applies our theme to the current ImGui context's style.
void apply_theme()
{
	ImGuiStyle& style = ImGui::GetStyle();

	// No 1px borders on panels, child regions or popups.
	style.WindowBorderSize = 0.0f;
	style.ChildBorderSize = 0.0f;
	style.PopupBorderSize = 0.0f;

	// Rounding everywhere: panels, frames (sliders/inputs), grabs, tabs.
	style.WindowRounding = ROUNDING;
	style.ChildRounding = ROUNDING;
	style.PopupRounding = ROUNDING;
	style.FrameRounding = ROUNDING;
	style.TabRounding = ROUNDING;

	// Slider grab: a chunky rounded square, not the default thin bar.
	style.GrabRounding = 4.0f;
	style.GrabMinSize = 18.0f;

	// The whole UI uses only the four palette colours. Every ImGuiCol is set
	// explicitly (no blanket loop) so each is easy to find and re-tune.
	const ImVec4 darkBlack = to_imvec4(math::Color::fromHex(palette::DARK_BLACK));
	const ImVec4 lightBlack = to_imvec4(math::Color::fromHex(palette::LIGHT_BLACK));
	const ImVec4 lighterBlack = to_imvec4(math::Color::fromHex(palette::LIGHTER_BLACK));
	const ImVec4 gray = to_imvec4(math::Color::fromHex(palette::GRAY));
	const ImVec4 white = to_imvec4(math::Color::fromHex(palette::WHITE));

	ImVec4* colors = style.Colors;

	// Text.
	colors[ImGuiCol_Text] = white;
	colors[ImGuiCol_TextDisabled] = white;
	colors[ImGuiCol_TextLink] = white;
	colors[ImGuiCol_TextSelectedBg] = white;

	// Window / panel backgrounds.
	colors[ImGuiCol_WindowBg] = lightBlack;
	colors[ImGuiCol_ChildBg] = lightBlack;
	colors[ImGuiCol_PopupBg] = lightBlack;
	colors[ImGuiCol_MenuBarBg] = lightBlack;
	colors[ImGuiCol_TitleBg] = lightBlack;
	colors[ImGuiCol_TitleBgActive] = lightBlack;
	colors[ImGuiCol_TitleBgCollapsed] = lightBlack;
	colors[ImGuiCol_ScrollbarBg] = lightBlack;

	// Borders (border sizes are 0, so keep them invisible on the panel).
	colors[ImGuiCol_Border] = lightBlack;
	colors[ImGuiCol_BorderShadow] = lightBlack;

	// Frames / inputs: black box, white grab / check.
	colors[ImGuiCol_FrameBg] = lightBlack;
	colors[ImGuiCol_FrameBgHovered] = lightBlack;
	colors[ImGuiCol_FrameBgActive] = lightBlack;
	colors[ImGuiCol_CheckMark] = white;
	colors[ImGuiCol_CheckboxSelectedBg] = lightBlack;
	// Blender-style drag fields: no visible grab, just the value in the box
	// (drag left/right to change; the cursor hints at it).
	const ImVec4 transparent(0.0f, 0.0f, 0.0f, 0.0f);
	colors[ImGuiCol_SliderGrab] = transparent;
	colors[ImGuiCol_SliderGrabActive] = transparent;
	colors[ImGuiCol_InputTextCursor] = white;
	colors[ImGuiCol_ScrollbarGrab] = darkBlack;
	colors[ImGuiCol_ScrollbarGrabHovered] = darkBlack;
	colors[ImGuiCol_ScrollbarGrabActive] = darkBlack;

	// Buttons (also the combo's arrow area).
	colors[ImGuiCol_Button] = lightBlack;
	colors[ImGuiCol_ButtonHovered] = lightBlack;
	colors[ImGuiCol_ButtonActive] = lightBlack;

	// Headers: selectables, dropdown items, tree nodes.
	colors[ImGuiCol_Header] = lightBlack;
	colors[ImGuiCol_HeaderHovered] = darkBlack;
	colors[ImGuiCol_HeaderActive] = lightBlack;

	// Separators.
	colors[ImGuiCol_Separator] = lightBlack;
	colors[ImGuiCol_SeparatorHovered] = lightBlack;
	colors[ImGuiCol_SeparatorActive] = lightBlack;

	// Resize grips.
	colors[ImGuiCol_ResizeGrip] = lightBlack;
	colors[ImGuiCol_ResizeGripHovered] = lightBlack;
	colors[ImGuiCol_ResizeGripActive] = lightBlack;

	// Tabs.
	colors[ImGuiCol_Tab] = darkBlack;
	colors[ImGuiCol_TabHovered] = darkBlack;
	colors[ImGuiCol_TabSelected] = darkBlack;
	colors[ImGuiCol_TabSelectedOverline] = lightBlack;
	colors[ImGuiCol_TabDimmed] = darkBlack;
	colors[ImGuiCol_TabDimmedSelected] = darkBlack;
	colors[ImGuiCol_TabDimmedSelectedOverline] = lightBlack;

	// Docking.
	colors[ImGuiCol_DockingPreview] = darkBlack;
	colors[ImGuiCol_DockingEmptyBg] = lightBlack;

	// Plots.
	colors[ImGuiCol_PlotLines] = gray;
	colors[ImGuiCol_PlotLinesHovered] = white;
	colors[ImGuiCol_PlotHistogram] = gray;
	colors[ImGuiCol_PlotHistogramHovered] = white;

	// Tables.
	colors[ImGuiCol_TableHeaderBg] = lightBlack;
	colors[ImGuiCol_TableBorderStrong] = darkBlack;
	colors[ImGuiCol_TableBorderLight] = darkBlack;
	colors[ImGuiCol_TableRowBg] = lightBlack;
	colors[ImGuiCol_TableRowBgAlt] = lightBlack;

	// Misc.
	colors[ImGuiCol_TreeLines] = darkBlack;
	colors[ImGuiCol_DragDropTarget] = darkBlack;
	colors[ImGuiCol_DragDropTargetBg] = darkBlack;
	colors[ImGuiCol_UnsavedMarker] = darkBlack;
	colors[ImGuiCol_NavCursor] = darkBlack;
	colors[ImGuiCol_NavWindowingHighlight] = darkBlack;
	colors[ImGuiCol_NavWindowingDimBg] = darkBlack;
	colors[ImGuiCol_ModalWindowDimBg] = darkBlack;

	style.DockingSeparatorSize = PADDING;
}

// See https://deepwiki.com/ocornut/imgui/9.1-multi-context-and-multi-window.
void create_imgui_contexts(entt::registry& registry)
{
	auto& assets = registry.ctx().get<core::Assets<core::BytesLoader>>();

	for (auto [entity, window, settings] :
		registry.view<engine::Window, UiSettings>(
			entt::exclude<ImGuiContext*>).each())
	{
		IMGUI_CHECKVERSION();
		ImGuiContext* context = ImGui::CreateContext();
		ImGui::SetCurrentContext(context); // probably redundant

		ImGuiIO& io = ImGui::GetIO();
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
		io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
		io.IniFilename = nullptr; // no imgui.ini

		apply_theme();

		// Load the UI font through the asset system and hand ImGui a view into
		// the asset-owned bytes (FontDataOwnedByAtlas = false). loadPersistent
		// keeps them alive for the whole atlas lifetime, as ImGui 1.92 requires.
		ImFontConfig fontConfig;
		fontConfig.FontDataOwnedByAtlas = false;

		// Lucide icon glyphs, merged into whichever face was added just before.
		static const ImWchar iconRange[] = { ICON_MIN_LC, ICON_MAX_16_LC, 0 };
		ImFontConfig iconConfig;
		iconConfig.FontDataOwnedByAtlas = false;
		iconConfig.MergeMode = true;
		iconConfig.PixelSnapH = true;

		const core::Asset<std::vector<std::byte>> iconFont =
			assets.loadPersistent(settings.iconFontUri);

		// Adds a face, then merges the icons into it, so icons render in any
		// weight (loadPersistent keeps the bytes alive for the atlas lifetime).
		const auto addFace =
			[&](const core::Asset<std::vector<std::byte>>& face)
		{
			io.Fonts->AddFontFromMemoryTTF(
				static_cast<void*>(face->data()),
				static_cast<int>(face->size()),
				FONT_SIZE, &fontConfig);
			io.Fonts->AddFontFromMemoryTTF(
				static_cast<void*>(iconFont->data()),
				static_cast<int>(iconFont->size()),
				ICON_SIZE, &iconConfig, iconRange);
		};

		// Fonts[0] = regular (default), [1] = bold, [2] = semi-bold. Merged
		// icon glyphs don't create new entries, so these indices hold.
		addFace(assets.loadPersistent(settings.fontUri));
		addFace(assets.loadPersistent(settings.boldFontUri));
		addFace(assets.loadPersistent(settings.semiBoldFontUri));

		// imgui_impl_glfw.h (line 13) says it supports multiple contexts.
		ImGui_ImplGlfw_InitForOther(window.platform.glfw(),
			/*install_callbacks=*/true);

		registry.emplace<ImGuiContext*>(entity, context);
	}
}

// Seed an initial Viewport for UiPresent cameras (the blit path doesn't, since
// they have no BlitPresent component) so an offscreen target exists on the first
// frame. Only cameras without one yet are seeded — thereafter build_scene_view
// drives the resolution from the exact pixel size the image is shown at, so the
// texture isn't resampled into a differently-sized rect (which reads as blur).
void compute_panel_viewport(entt::registry& registry)
{
	for (auto [entity, rendersTo] :
		registry.view<UiPresent, engine::Relation<engine::RendersTo>>(
			entt::exclude<engine::Viewport>).each())
	{
		const auto* window = registry.try_get<engine::Window>(rendersTo);
		if (!window)
		{
			continue;
		}

		const uint32_t windowWidth = window->platform.width();
		const uint32_t windowHeight = window->platform.height();
		const uint32_t sidebar = static_cast<uint32_t>(SIDEBAR_WIDTH);

		const engine::Viewport viewport{
			.x = 0,
			.y = 0,
			.width = windowWidth > sidebar ? windowWidth - sidebar : 0,
			.height = windowHeight,
		};

		registry.emplace_or_replace<engine::Viewport>(entity, viewport);
	}
}

void init_imgui_wgpu_backend(entt::registry& registry)
{
	for (auto [entity, imguiContext, surfaceTarget] :
		registry.view<ImGuiContext*, engine::SurfaceTarget>().each())
	{
		ImGui::SetCurrentContext(imguiContext);

		if (ImGui::GetIO().BackendRendererUserData)
		{
			// TODO: handle also format changes?
			continue; // already initialized
		}

		ImGui_ImplWGPU_InitInfo info{};
		info.Device = registry.ctx().get<graphics::Device>().wgpu().Get();
		info.NumFramesInFlight = 3;
		info.RenderTargetFormat =
			static_cast<WGPUTextureFormat>(surfaceTarget.texture.GetFormat());
		ImGui_ImplWGPU_Init(&info);
	}
}

void build_menu_bar()
{
	// The main menu bar's height is FontSize + FramePadding.y * 2, so a taller
	// vertical frame padding gives a taller bar.
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding,
		ImVec2(ImGui::GetStyle().FramePadding.x, MENU_BAR_PADDING_Y));

	const bool open = ImGui::BeginMainMenuBar();
	ImGui::PopStyleVar();

	if (!open)
	{
		return;
	}

	// Render the hamburger bigger than the body text (the submenus below stay
	// at the normal size — the font is popped right after the label).
	ImGui::PushFont(nullptr, 22.0f);
	const bool menuOpen = ImGui::BeginMenu(ICON_LC_MENU);
	ImGui::PopFont();

	if (menuOpen)
	{
		if (ImGui::BeginMenu("File"))
		{
			ImGui::MenuItem("Open...");
			ImGui::EndMenu();
		}

		if (ImGui::BeginMenu("Help"))
		{
			ImGui::MenuItem("About");
			ImGui::EndMenu();
		}

		ImGui::EndMenu();
	}

	ImGui::EndMainMenuBar();
}


// Fixed column pinned to the right — cannot be moved or docked. It hosts a
// nested dockspace; the registered Panels dock into it and rearrange there.
void build_side_bar(entt::registry& mainRegistry)
{
	const ImGuiViewport* viewport = ImGui::GetMainViewport();

	ImGui::SetNextWindowPos(ImVec2(
		viewport->WorkPos.x + viewport->WorkSize.x - SIDEBAR_WIDTH,
		viewport->WorkPos.y + PADDING));
	ImGui::SetNextWindowSize(ImVec2(
		SIDEBAR_WIDTH, viewport->WorkSize.y - PADDING));

	const ImGuiWindowFlags flags =
		ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
		ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
		ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoDocking;

	ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
	ImGui::Begin("Sidebar", nullptr, flags);
	ImGui::PopStyleVar();

	const ImGuiID sidebarDock = ImGui::GetID("SidebarDock");
	if (ImGui::DockBuilderGetNode(sidebarDock) == nullptr)
	{
		ImGui::DockBuilderAddNode(sidebarDock, ImGuiDockNodeFlags_DockSpace);
		ImGui::DockBuilderSetNodeSize(sidebarDock,
			ImGui::GetContentRegionAvail());

		// Dock every registered panel here by default; the user can rearrange.
		for (auto [entity, panel] : mainRegistry.view<Panel>().each())
		{
			ImGui::DockBuilderDockWindow(panel.title.c_str(), sidebarDock);
		}
		ImGui::DockBuilderFinish(sidebarDock);
	}

	// Semi-bold tab labels + bigger tabs: the dock node's tab bar is rendered
	// during DockSpace(), so it picks up the pushed font and frame padding
	// (which drives tab height/width). Fonts[2] = semi-bold.
	ImGui::PushFont(ImGui::GetIO().Fonts->Fonts[2], 0.0f);
	ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(14.0f, 8.0f));
	ImGui::DockSpace(sidebarDock, ImVec2(0.0f, 0.0f),
		ImGuiDockNodeFlags_None);
	ImGui::PopStyleVar();
	ImGui::PopFont();

	ImGui::End();
}

// Draws each registered Panel at top level, so it docks into the sidebar's
// nested dockspace. Content comes from the panel's own draw() callback — the ui
// module knows nothing about what a given panel shows.
void build_panels(entt::registry& mainRegistry)
{
	for (auto [entity, panel] : mainRegistry.view<Panel>().each())
	{
		if (!panel.open)
		{
			continue;
		}

		if (ImGui::Begin(panel.title.c_str(), &panel.open))
		{
			panel.draw(mainRegistry);
		}
		ImGui::End();

		// The close button (X) flips open to false during Begin; run the close
		// hook once so the panel can release what it owns.
		if (!panel.open && panel.onClose)
		{
			panel.onClose(mainRegistry);
		}
	}
}

// Fixed viewport pinned to the left — not dockable/movable. Draws the scene of
// the ScenePanel camera bound to this window as an image.
void build_scene_view(entt::registry& registry, entt::entity windowEntity)
{
	for (auto [cameraEntity, rendersTo, colorTargets] :
		registry.view<UiPresent, engine::Relation<engine::RendersTo>,
			engine::ViewColorTargets>().each())
	{
		if (rendersTo.target != windowEntity)
		{
			continue; // belongs to another window
		}

		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		const float sceneWidth =
			viewport->WorkSize.x - SIDEBAR_WIDTH - PADDING;

		ImGui::SetNextWindowPos(ImVec2(
			viewport->WorkPos.x, viewport->WorkPos.y + PADDING));
		ImGui::SetNextWindowSize(ImVec2(
			sceneWidth, viewport->WorkSize.y - PADDING));

		const ImGuiWindowFlags flags =
			ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove |
			ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse |
			ImGuiWindowFlags_NoScrollbar |
			ImGuiWindowFlags_NoBringToFrontOnFocus |
			ImGuiWindowFlags_NoDocking |
			// The viewport must not capture the mouse — the camera controller
			// reads it directly. Without this, hovering the scene would set
			// io.WantCaptureMouse and block camera control.
			ImGuiWindowFlags_NoInputs;

		ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
		ImGui::Begin("Scene", nullptr, flags);

		// Round the image corners to match the panel (a plain Image is a square
		// quad, so window rounding alone wouldn't show on it).
		const ImVec2 imageMin = ImGui::GetCursorScreenPos();
		const ImVec2 available = ImGui::GetContentRegionAvail();
		const ImVec2 imageMax = ImVec2(
			imageMin.x + available.x, imageMin.y + available.y);
		ImGui::GetWindowDrawList()->AddImageRounded(
			reinterpret_cast<ImTextureID>(colorTargets.current().view.Get()),
			imageMin, imageMax, ImVec2(0.0f, 0.0f), ImVec2(1.0f, 1.0f),
			IM_COL32_WHITE, ROUNDING);

		ImGui::End();
		ImGui::PopStyleVar();

		// Drive the camera's render resolution from the exact pixel size we show
		// the image at (DisplaySize is pinned to the surface, so ImGui units are
		// framebuffer pixels here). This keeps the offscreen texture 1:1 with the
		// image rect — otherwise it's resampled into a different size, i.e. blur.
		if (available.x >= 1.0f && available.y >= 1.0f)
		{
			entt::registry& mainRegistry =
				registry.ctx().get<engine::MainRegistry>();
			const entt::entity mainCamera =
				registry.get<engine::MainEntity>(cameraEntity).entity;
			mainRegistry.emplace_or_replace<engine::Viewport>(mainCamera,
				engine::Viewport{
					.x = 0,
					.y = 0,
					.width = static_cast<uint32_t>(available.x),
					.height = static_cast<uint32_t>(available.y) });
		}
	}
}

void build_ui(entt::registry& registry)
{
	entt::registry& mainRegistry = registry.ctx().get<engine::MainRegistry>();

	for (auto [windowEntity, imguiContext, surfaceTarget] :
		registry.view<ImGuiContext*, engine::SurfaceTarget>().each())
	{
		ImGui::SetCurrentContext(imguiContext);

		ImGui_ImplWGPU_NewFrame();
		ImGui_ImplGlfw_NewFrame();

		// Pin ImGui's display size to the surface we actually draw into. During
		// a resize the surface lags GLFW's framebuffer by a frame, and if ImGui
		// used GLFW's (larger) size it would emit a scissor bigger than the
		// render area — which WebGPU treats as a fatal error.
		ImGuiIO& io = ImGui::GetIO();
		io.DisplaySize = ImVec2(
			static_cast<float>(surfaceTarget.texture.GetWidth()),
			static_cast<float>(surfaceTarget.texture.GetHeight()));
		io.DisplayFramebufferScale = ImVec2(1.0f, 1.0f);

		ImGui::NewFrame();

		build_menu_bar();

		build_scene_view(registry, windowEntity);
		build_side_bar(mainRegistry);
		build_panels(mainRegistry);

		ImGui::Render(); // cals ImGui::EndFrame internally

		// Report to the main world whether ImGui owns the pointer/keyboard this
		// frame, so the camera controller ignores input over UI. ImGui latches
		// capture on press, so a drag begun on UI keeps capturing as it crosses
		// into the (NoInputs) viewport.
		const entt::entity mainWindow =
			registry.get<engine::MainEntity>(windowEntity).entity;
		mainRegistry.emplace_or_replace<engine::InputCaptured>(mainWindow,
			engine::InputCaptured{
				.isMouseCaptured = io.WantCaptureMouse,
				.isKeyboardCaptured = io.WantCaptureKeyboard });
	}
}

void draw_ui(entt::registry& registry)
{
	for (auto [entity, imguiContext, surfaceTarget] :
	registry.view<ImGuiContext*, engine::SurfaceTarget>().each())
	{
		const wgpu::RenderPassEncoder passEncoder =
				registry.ctx().get<engine::DrawContext>().encoder.beginRenderPass({
					.label = "ui",
					.colorAttachments = {
						wgpu::RenderPassColorAttachment{
							.view = surfaceTarget.view,
							// Load, not clear.
							.loadOp = wgpu::LoadOp::Load,
							.storeOp = wgpu::StoreOp::Store,
						},
					}});

		ImGui::SetCurrentContext(imguiContext);

		ImGui_ImplWGPU_RenderDrawData(ImGui::GetDrawData(),
			passEncoder.Get());

		passEncoder.End();
	}
}

} // anonymous namespace

void UiPlugin::require(engine::Engine& engine)
{
	OP_REQUIRE_PLUGIN(UiPlugin, engine::SurfacePlugin);
	OP_REQUIRE_PLUGIN(UiPlugin, engine::FileSystemPlugin);
}

void UiPlugin::build(engine::Engine& engine)
{
	// The ui module owns its fonts under ui/assets; expose them as "ui://".
	engine.registry<engine::Main>().ctx().get<core::FileSystem>()
		.mount("ui", OP_UI_ASSETS_DIRECTORY);

	OP_ADD_SYSTEM(engine::Main, engine::PreUpdate, create_imgui_contexts);

	OP_ADD_SYSTEM(engine::Main, engine::PostUpdate, compute_panel_viewport);

	OP_ADD_SYSTEM(engine::Render, engine::Extract,
		engine::extract::copy<ImGuiContext*>);

	OP_ADD_SYSTEM(engine::Render, engine::Extract,
		engine::extract::copy<UiPresent>);

	OP_ADD_SYSTEM(engine::Render, engine::Prepare, init_imgui_wgpu_backend);

	OP_ADD_SYSTEM(engine::Render, engine::Draw, build_ui);
}

void UiPlugin::finish(engine::Engine& engine)
{
	// Runs after post_process_blit (also added in finish()), so the UI
	// composites on top of the scene instead of being cleared by the blit.
	OP_ADD_SYSTEM(engine::Render, engine::Draw, draw_ui);
}

} // namespace ui