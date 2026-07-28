#include "engine/UiPlugin.hpp"

#include <cstddef>
#include <vector>

#include <GLFW/glfw3.h>
#include <entt/entt.hpp>
#include <imgui.h>
#include <webgpu/webgpu_cpp.h>

#include "core/Assets.hpp"
#include "core/BytesLoader.hpp"
#include "engine/Engine.hpp"
#include "engine/FileSystemPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/SurfacePlugin.hpp"
#include "engine/WindowPlugin.hpp"
#include "graphics/Device.hpp"
#include "platform/Window.hpp"
#include "ui/Overlay.hpp"

namespace engine
{

// TODO: whole UI logic, as structured right now, will probably
// not work if/when multi-threading (pipelined rendering) arrives.

namespace // anonymous
{

void capture_ui_input(entt::registry& registry)
{
	for (auto [entity, windowOverlay] : registry.view<WindowOverlay>().each())
	{
		const ui::Overlay& overlay = *windowOverlay.overlay;
		registry.emplace_or_replace<UiInputCapture>(entity,
			UiInputCapture{
				overlay.wantsMouse(),
				overlay.wantsKeyboard()
			});
	}
}

void begin_ui(entt::registry& registry)
{
	for (auto [entity, windowOverlay, window] :
		registry.view<WindowOverlay, Window>().each())
	{
		ui::Overlay& overlay = *windowOverlay.overlay;

		if (!overlay.isConfigured())
		{
			continue;
		}

		overlay.beginFrame(window.platform.width(), window.platform.height());
	}
}

void end_ui(entt::registry& registry)
{
	for (auto [entity, windowOverlay] : registry.view<WindowOverlay>().each())
	{
		ui::Overlay& overlay = *windowOverlay.overlay;

		if (!overlay.isConfigured())
		{
			continue;
		}

		overlay.endFrame();
	}
}

void draw_ui(entt::registry& registry)
{
	for (auto [entity, windowOverlay, surfaceTarget] :
		registry.view<WindowOverlay, SurfaceTarget>().each())
	{
		ui::Overlay& overlay = *windowOverlay.overlay;

		overlay.configure(static_cast<wgpu::Device&>(
			registry.ctx().get<graphics::Device>()),
			surfaceTarget.texture.GetFormat());

		const wgpu::RenderPassEncoder pass =
			registry.ctx().get<DrawContext>().encoder.beginRenderPass({
				.label = "imgui",
				.colorAttachments = {
					wgpu::RenderPassColorAttachment{
						.view = surfaceTarget.view,
						// Load, not clear.
						.loadOp = wgpu::LoadOp::Load,
						.storeOp = wgpu::StoreOp::Store,
					},
				}});

		overlay.draw(pass);
		pass.End();
	}
}

} // anonymous namespace


void UiSettings::on_construct(entt::registry &registry, entt::entity entity)
{
	ui::OverlayDescriptor descriptor{
		.window =
			static_cast<GLFWwindow*>(registry.get<Window>(entity).platform),
	};

	const UiSettings& settings = registry.get<UiSettings>(entity);
	if (settings.fontUri)
	{
		descriptor.font = registry.ctx().get<core::Assets<core::BytesLoader>>()
			.load(*settings.fontUri);
	}

	registry.emplace<WindowOverlay>(entity,
		std::make_shared<ui::Overlay>(descriptor));
}

void UiSettings::on_destroy(entt::registry &registry, entt::entity entity)
{
	registry.remove<WindowOverlay>(entity);
}

void UiPlugin::require(Engine& engine)
{
	// TODO: require BlitPlugin, as draw_ui needs to run after blit?
	OP_REQUIRE_PLUGIN(UiPlugin, SurfacePlugin);
	OP_REQUIRE_PLUGIN(UiPlugin, FileSystemPlugin);
}

void UiPlugin::build(Engine& engine)
{
	OP_ADD_SYSTEM(Main, PreUpdate, capture_ui_input);

	OP_ADD_SYSTEM(Main, PostUpdate, begin_ui).before<UiBuildSet>();
	OP_ADD_SYSTEM(Main, PostUpdate, end_ui).after<UiBuildSet>();

	OP_ADD_SYSTEM(Render, Extract, extract::copy<WindowOverlay>);
}

void UiPlugin::finish(Engine& engine)
{
	// NOTE: this is a "hack" to add UI rendering after all the other draw
	// systems, as it needs to run last (mirroring BlitPlugin).
	OP_ADD_SYSTEM(Render, Draw, draw_ui);
}

} // namespace engine