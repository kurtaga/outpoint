#include "ui/UiPlugin.hpp"

#include <array>
#include <vector>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_wgpu.h>

#include "core/FileSystem.hpp"
#include "core/BytesLoader.hpp"
#include "core/Assets.hpp"
#include "graphics/Device.hpp"
#include "engine/Engine.hpp"
#include "engine/WindowPlugin.hpp"
#include "engine/SurfacePlugin.hpp"
#include "engine/FileSystemPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/CameraPlugin.hpp"
#include "engine/CompositePlugin.hpp"
#include "engine/LinesPlugin.hpp"
#include "engine/TransformPlugin.hpp"
#include "engine/VisibilityPlugin.hpp"
#include "tiles3d/TilesPlugin.hpp"
#include "ui/detail/IconsLucide.hpp"
#include "ui/detail/DearImGuiStyle.hpp"

namespace ui
{

namespace // anonymous
{

Fonts load_fonts(core::Assets<core::BytesLoader>& assets,
	const UiSettings& settings)
{
	ImFontAtlas* atlas = ImGui::GetIO().Fonts;

	Fonts fonts;

	for (const FontDescriptor& descriptor : settings.fontDescriptors)
	{
		if (descriptor.uri.empty())
		{
			continue;
		}

		const core::Asset<std::vector<std::byte>> bytes =
			assets.loadPersistent(descriptor.uri);

		static const ImWchar ICON_RANGE[] = {
			ICON_MIN_LC, ICON_MAX_LC, 0 };

		ImFontConfig cfg;
		cfg.FontDataOwnedByAtlas = false;
		// Inter ships hundreds of glyphs that collide with Lucide's icon range.
		// Since the Inter font is the first merge source,
		// it would win those codepoints and shadow the Lucide icons.
		// That's why we exclude the icon range so they fall through to Lucide.
		cfg.GlyphExcludeRanges = ICON_RANGE;

		ImFont* font = atlas->AddFontFromMemoryTTF(bytes->data(),
			static_cast<int>(bytes->size()), descriptor.size, &cfg);

		// Merge Lucide icons into each font.
		const core::Asset<std::vector<std::byte>> iconBytes =
			assets.loadPersistent("ui://fonts/lucide.ttf");

		ImFontConfig iconCfg;
		iconCfg.MergeMode = true;
		iconCfg.FontDataOwnedByAtlas = false;
		// See https://github.com/ocornut/imgui/issues/4127.
		iconCfg.GlyphOffset = { 0.0f, descriptor.size * (0.5f * 1.0f - 0.3f) };
		atlas->AddFontFromMemoryTTF(iconBytes->data(),
			static_cast<int>(iconBytes->size()), descriptor.size,
			&iconCfg, ICON_RANGE);
		fonts.imFonts.emplace(descriptor.id, font);
	}

	return fonts;
}

// See https://deepwiki.com/ocornut/imgui/9.1-multi-context-and-multi-window.
void create_imgui_contexts(entt::registry& registry)
{
	auto& assets = registry.ctx().get<core::Assets<core::BytesLoader>>();

	for (auto [entity, window, settings] : registry.view<engine::Window,
		UiSettings>(entt::exclude<ImGuiContext*>).each())
	{
		IMGUI_CHECKVERSION();
		ImGuiContext* context = ImGui::CreateContext();
		ImGui::SetCurrentContext(context); // probably redundant

		ImGuiIO& io = ImGui::GetIO();
		// NOTE: keyboard nav deliberately off. With it on, ImGui reports
		// WantCaptureKeyboard whenever any window is focused, which in a docked
		// layout is always, so InputCaptured::isKeyboardCaptured would block
		// every keyboard control in the engine.
		io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
		io.IniFilename = nullptr; // no imgui.ini

		Fonts fonts = load_fonts(assets, settings);

		style::apply(settings.palette);

		// imgui_impl_glfw.h (line 13) says it supports multiple contexts.
		ImGui_ImplGlfw_InitForOther(window.platform.glfw(),
			/*install_callbacks=*/true);

		registry.emplace<Fonts>(entity, std::move(fonts));
		registry.emplace<ImGuiContext*>(entity, context);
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

		// TODO: understand better and probably
		// need to handle texture format better.
		ImGui_ImplWGPU_InitInfo info{};
		info.Device = registry.ctx().get<graphics::Device>().wgpu().Get();
		info.NumFramesInFlight = 3;
		info.RenderTargetFormat =
			static_cast<WGPUTextureFormat>(surfaceTarget.texture.GetFormat());
		ImGui_ImplWGPU_Init(&info);
	}
}

void begin_ui_frame(entt::registry& registry)
{
	for (auto [windowEntity, imguiContext] :
		registry.view<ImGuiContext*>().each())
	{
		ImGui::SetCurrentContext(imguiContext);

		// Has init_imgui_wgpu_backend ran (in Render world)?
		if (!ImGui::GetIO().BackendRendererUserData)
		{
			continue;
		}

		ImGui_ImplGlfw_NewFrame();
		ImGui::NewFrame();
	}
}

void end_ui_frame(entt::registry& registry)
{
	for (auto [windowEntity, imguiContext] :
		registry.view<ImGuiContext*>().each())
	{
		ImGui::SetCurrentContext(imguiContext);

		if (!ImGui::GetIO().BackendRendererUserData)
		{
			continue;
		}

		ImGui::Render(); // calls ImGui::EndFrame internally
	}
}

void draw_ui(entt::registry& renderRegistry)
{
	for (auto [entity, imguiContext, surfaceTarget] :
		renderRegistry.view<ImGuiContext*, engine::SurfaceTarget>().each())
	{
		ImGui::SetCurrentContext(imguiContext);

		// TODO: understand better what this does internally.
		ImGui_ImplWGPU_NewFrame();

		ImDrawData* drawData = ImGui::GetDrawData();
		if (!drawData || !drawData->Valid)
		{
			continue; // UI not built (e.g. first frame)
		}

		const wgpu::RenderPassEncoder passEncoder = renderRegistry.ctx()
			.get<engine::DrawContext>().encoder.beginRenderPass({
				.label = "ui",
				.colorAttachments = {
					wgpu::RenderPassColorAttachment{
						.view = surfaceTarget.view,
						// Load, not clear.
						.loadOp = wgpu::LoadOp::Load,
						.storeOp = wgpu::StoreOp::Store,
					},
				}});

		ImGui_ImplWGPU_RenderDrawData(drawData, passEncoder.Get());

		passEncoder.End();
	}
}

// Outlines the entity selected in Entities, so picking a row shows its extent.
// Immediate mode, so this re-submits the box every frame.
void draw_selection_bounds(entt::registry& registry)
{
	const entt::entity selected = registry.ctx().get<Selection>().entity;
	if (selected == entt::null || !registry.valid(selected))
	{
		return;
	}

	constexpr math::Color color = math::Color::fromHex(0xFFFFFF);

	const auto* worldTransform =
		registry.try_get<engine::WorldTransform>(selected);

	// A camera has no extent, so show what it can see instead.
	const auto* projection =
		registry.try_get<engine::PerspectiveProjection>(selected);
	if (projection != nullptr && worldTransform != nullptr)
	{
		// The frustum is unbounded, so this is only how far to draw it. A camera
		// that never renders has an empty viewport, hence the fallback.
		constexpr double DRAWN_DEPTH_METRES = 500.0;
		constexpr double FALLBACK_ASPECT_RATIO = 16.0 / 9.0;

		const auto* camera = registry.try_get<engine::Camera>(selected);
		const double aspectRatio = camera != nullptr
			? camera->pixelViewport.aspectRatio().value_or(
				FALLBACK_ASPECT_RATIO)
			: FALLBACK_ASPECT_RATIO;

		registry.ctx().get<engine::Lines>().add(engine::wireframe::frustum(
			worldTransform->localToWorld, projection->verticalFov, aspectRatio,
			projection->nearPlane, DRAWN_DEPTH_METRES, color));

		return;
	}

	// TODO: tile entities carry no LocalBounds yet, so they get no box until
	// LocalBounds can hold an oriented volume.
	const auto* worldBounds = registry.try_get<engine::WorldBounds>(selected);
	if (!worldBounds)
	{
		return; // nothing with an extent, e.g. a window
	}

	registry.ctx().get<engine::Lines>().add(
		engine::wireframe::obb(worldBounds->volume, color));
}

} // anonymous namespace

void UiPlugin::require(engine::Engine& engine)
{
	OP_REQUIRE_PLUGIN(UiPlugin, engine::SurfacePlugin);
	OP_REQUIRE_PLUGIN(UiPlugin, engine::FileSystemPlugin);
}

void UiPlugin::build(engine::Engine& engine)
{
	engine.registry<engine::Main>().ctx().get<core::FileSystem>()
		.mount("ui", OP_UI_ASSETS_DIRECTORY);

	// Shared UI selection, written by the Outliner, read by the Inspector.
	engine.registry<engine::Main>().ctx().emplace<Selection>();

	OP_ADD_SYSTEM(engine::Main, engine::PreUpdate, create_imgui_contexts);

	// PostUpdate, so the selected entity's WorldTransform is this frame's.
	OP_ADD_SYSTEM(engine::Main, engine::PostUpdate, draw_selection_bounds);

	OP_ADD_SYSTEM(engine::Main, engine::PreUpdate, begin_ui_frame)
		.before<BuildSet>();
	OP_ADD_SYSTEM(engine::Main, engine::PreUpdate, end_ui_frame)
		.after<BuildSet>();

	// TODO: should probably extract only draw data (pipelined rendering).
	OP_ADD_SYSTEM(engine::Render, engine::Extract,
		engine::extract::copy<ImGuiContext*>);

	OP_ADD_SYSTEM(engine::Render, engine::Prepare, init_imgui_wgpu_backend);

	OP_ADD_SYSTEM(engine::Render, engine::Draw, draw_ui)
		.in<DrawSet>().after<engine::CompositeSet>();
}

} // namespace ui