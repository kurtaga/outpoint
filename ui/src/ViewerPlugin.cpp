#include "ui/ViewerPlugin.hpp"

#include <cstdint>
#include <string>

#include <imgui.h>

#include "engine/CameraPlugin.hpp"
#include "engine/Engine.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/InputPlugin.hpp"
#include "engine/MainPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "ui/DockingPlugin.hpp"
#include "ui/UiPlugin.hpp"
#include "ui/detail/IconsLucide.hpp"

namespace ui
{

namespace // anonymous
{

ImTextureID encode_viewer_texture(entt::entity renderEntity)
{
	return static_cast<ImTextureID>(entt::to_integral(renderEntity)) + 1;
}

entt::entity decode_viewer_texture(ImTextureID id)
{
	return static_cast<entt::entity>(static_cast<entt::id_type>(id - 1));
}

void build_viewers(entt::registry& registry)
{
	for (auto [window, imguiContext] : registry.view<ImGuiContext*>().each())
	{
		ImGui::SetCurrentContext(imguiContext);

		ImGuiIO& io = ImGui::GetIO();
		if (!io.BackendRendererUserData)
		{
			continue;
		}

		// Optional dependency on DockingPlugin.
		const DockSpace* dockspace = registry.try_get<DockSpace>(window);

		bool overImage = false;

		for (auto [entity, dockable, camera, rendersTo] : registry
				 .view<Viewer, Dockable, engine::Camera,
					 engine::Relation<engine::RendersTo>>()
				 .each())
		{

			if (rendersTo.target != window)
			{
				continue; // another window's camera
			}

			if (!dockable.isOpen)
			{
				// A closed viewer neither renders nor holds input focus.
				registry.remove<engine::ActiveCamera>(entity);
				registry.remove<engine::IsInputFocused>(entity);

				continue;
			}

			// An open viewer renders its camera.
			if (!registry.all_of<engine::ActiveCamera>(entity))
			{
				registry.emplace<engine::ActiveCamera>(entity);
			}

			const std::string name = dockable.title + "###viewer" +
				std::to_string(entt::to_integral(entity));

			if (dockspace != nullptr)
			{
				ImGui::SetNextWindowDockID(
					dockspace->id, ImGuiCond_FirstUseEver);
			}

			ImGui::PushStyleVar(
				ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
			ImGui::Begin(name.c_str(),
				dockable.isClosable ? &dockable.isOpen : nullptr,
				ImGuiWindowFlags_NoScrollbar |
					ImGuiWindowFlags_NoScrollWithMouse);
			ImGui::PopStyleVar();

			bool hovered = false;

			const ImVec2 availableRegion = ImGui::GetContentRegionAvail();
			const ImVec2 cursorPosition = ImGui::GetCursorScreenPos();
			if (availableRegion.x > 0.0f && availableRegion.y > 0.0f)
			{
				camera.pixelViewport = {
					.x = static_cast<std::uint32_t>(cursorPosition.x),
					.y = static_cast<std::uint32_t>(cursorPosition.y),
					.width = static_cast<std::uint32_t>(availableRegion.x),
					.height = static_cast<std::uint32_t>(availableRegion.y),
				};

				if (const engine::RenderEntity* renderEntity =
						registry.try_get<engine::RenderEntity>(entity))
				{
					ImGui::Image(encode_viewer_texture(renderEntity->entity),
						availableRegion);
					hovered = ImGui::IsItemHovered();
				}
			}

			// The hovered viewport owns input this frame, controllers read
			// engine::IsInputFocused, so only this viewer's camera responds.
			if (hovered)
			{
				registry.emplace_or_replace<engine::IsInputFocused>(entity);
			}
			else
			{
				registry.remove<engine::IsInputFocused>(entity);
			}
			overImage |= hovered;

			ImGui::End();
		}

		registry.emplace_or_replace<engine::IsInputCaptured>(window,
			engine::IsInputCaptured{
				.isMouseCaptured = io.WantCaptureMouse && !overImage,
				// TODO: research why not wantKeyboardCapture?
				.isKeyboardCaptured = io.WantTextInput,
			});
	}
}

void resolve_viewer_textures(entt::registry& renderRegistry)
{
	for (auto [entity, imguiContext] :
		renderRegistry.view<ImGuiContext*>().each())
	{
		ImGui::SetCurrentContext(imguiContext);

		ImDrawData* drawData = ImGui::GetDrawData();
		if (drawData == nullptr || !drawData->Valid)
		{
			continue; // UI not built (e.g. first frame)
		}

		for (ImDrawList* drawList : drawData->CmdLists)
		{
			for (ImDrawCmd& cmd : drawList->CmdBuffer)
			{
				// Dear ImGui's own textures (font atlas) carry _TexData.
				if (cmd.TexRef._TexData != nullptr)
				{
					continue; // skip font textures
				}

				const entt::entity renderEntity =
					decode_viewer_texture(cmd.TexRef._TexID);

				const engine::ViewColorTargets* colorTargets =
					renderRegistry.valid(renderEntity)
					? renderRegistry.try_get<engine::ViewColorTargets>(
						  renderEntity)
					: nullptr;

				if (colorTargets != nullptr)
				{
					cmd.TexRef = ImTextureRef(reinterpret_cast<void*>(
						colorTargets->current().view->Get()));
				}
				else
				{
					cmd.TexRef = ImTextureRef(); // unresolved, draw nothing
					cmd.ElemCount = 0;
				}
			}
		}
	}
}

} // anonymous namespace

void ViewerPlugin::require(engine::Engine& engine)
{
	OP_REQUIRE_PLUGIN(ViewerPlugin, UiPlugin);
	// TODO: viewer currently requires a dock space and dockable component.
	// Think about dropping this constraint.
	OP_REQUIRE_PLUGIN(ViewerPlugin, DockingPlugin);
}

void ViewerPlugin::build(engine::Engine& engine)
{
	auto viewers =
		engine.addSystem<engine::Main, engine::PreUpdate>(&build_viewers)
			.label("build_viewers")
			.in<BuildSet>();
	if (engine.hasPlugin<DockingPlugin>())
	{
		viewers.in<DockBuildSet>();
	}

	OP_ADD_SYSTEM(engine::Render, engine::Draw, resolve_viewer_textures)
		.before<DrawSet>();
}

} // namespace ui
