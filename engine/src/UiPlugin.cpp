#include "engine/UiPlugin.hpp"

#include <entt/entt.hpp>
#include <imgui.h>
#include <webgpu/webgpu_cpp.h>

#include "engine/Engine.hpp"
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

namespace // anonymous
{

struct WindowOverlay
{
	std::shared_ptr<ui::Overlay> overlay;
};

void draw_demo(const UiDrawEvent& event)
{
	ImGui::ShowDemoWindow();
}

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

void draw_ui(entt::registry& registry)
{
	entt::registry& mainRegistry = registry.ctx().get<MainRegistry>();
	auto& dispatcher = mainRegistry.ctx().get<entt::dispatcher>();

	for (auto [entity, windowOverlay, mainEntity, surfaceTarget] :
		registry.view<WindowOverlay, MainEntity, SurfaceTarget>().each())
	{
		ui::Overlay& overlay = *windowOverlay.overlay;

		overlay.configure(static_cast<wgpu::Device&>(
			registry.ctx().get<graphics::Device>()),
			surfaceTarget.texture.GetFormat());
		overlay.tick();

		dispatcher.trigger(UiDrawEvent{ mainEntity });

		const wgpu::RenderPassEncoder pass =
			registry.ctx().get<DrawContext>().encoder.beginRenderPass({
				.label = "imgui",
				.colorAttachments = {
					wgpu::RenderPassColorAttachment{
						.view = surfaceTarget.view,
						// Load, not Clear: draw over the blitted scene.
						.loadOp = wgpu::LoadOp::Load,
						.storeOp = wgpu::StoreOp::Store,
					},
				}});

		overlay.render(pass);
		pass.End();
	}
}

} // anonymous namespace

void UiSettings::on_construct(entt::registry &registry, entt::entity entity)
{
	registry.emplace<WindowOverlay>(entity,
		std::make_shared<ui::Overlay>(
			static_cast<GLFWwindow*>(
				registry.get<Window>(entity).platform)));
}

void UiSettings::on_destroy(entt::registry &registry, entt::entity entity)
{
	registry.remove<WindowOverlay>(entity);
}

void UiPlugin::require(Engine& engine)
{
	// TODO: require BlitPlugin, as draw_ui needs to run after blit?
	OP_REQUIRE_PLUGIN(UiPlugin, SurfacePlugin);
}

void UiPlugin::build(Engine& engine)
{
	engine.registry<Main>().ctx().get<entt::dispatcher>()
		.sink<UiDrawEvent>().connect<&draw_demo>();

	engine.addSystem<Main, PreUpdate>(capture_ui_input);

	engine.addSystem<Render, Extract>(systems::extract_copy<WindowOverlay>);
}

void UiPlugin::finish(Engine& engine)
{
	// NOTE: this is a "hack" to add UI rendering after all the other draw
	// systems, as it needs to run last (mirroring BlitPlugin).
	// TODO: make a macro for adding systems
	// that automatically appends the label.
	engine.addSystem<Render, Draw>(draw_ui).label("draw_ui");
}

} // namespace engine