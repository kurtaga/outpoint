#pragma once

#include <cstdint>
#include <cassert>

#include <entt/entt.hpp>
#include <webgpu/webgpu_cpp.h>

#include "engine/detail/RenderCaches.hpp"

#include "renderer/Surface.hpp"

namespace engine
{

enum class RenderTargetType : uint8_t
{
	Window,
	Texture
};

struct RenderTarget
{
	RenderTargetType type = RenderTargetType::Window;

	// Set only when type is set to Texture.
	entt::id_type textureId = 0;

	// TODO: multi window support.
};

// Render world component.
struct ResolvedRenderTarget
{
	wgpu::TextureView textureView;
	uint32_t width = 0;
	uint32_t height = 0;
	wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
};

namespace extract
{

void clone_render_target(entt::registry&& mainWorld,
    entt::registry&& renderWorld)
{
    
}

} // namespace extract

namespace prepare
{

inline ResolvedRenderTarget resolve_render_target(const RenderTarget& target,
    entt::registry& renderWorld)
{
    if (target.type == RenderTargetType::Texture)
    {
        auto& textureCache = renderWorld.ctx().get<TextureCache>();

        assert(textureCache.contains(target.textureId) &&
            "Can not resolve render target, unknown texture id.");

        auto& texture = *textureCache[target.textureId];

        return ResolvedRenderTarget{
                .textureView = texture.createView(),
                .width = texture.width(),
                .height = texture.height(),
                .format = texture.format()
        };
    }
    else
    {
        auto* surfaceTarget =
            renderWorld.ctx().find<renderer::SurfaceTarget>();

        assert(surfaceTarget &&
            "Can not resolve render target, surface texture not acquired.");
       
        return ResolvedRenderTarget{
                .textureView = surfaceTarget->view,
                .width = surfaceTarget->width,
                .height = surfaceTarget->height,
                .format = surfaceTarget->format
        };
    }
}

} // namespace prepare

} // namespace engine
