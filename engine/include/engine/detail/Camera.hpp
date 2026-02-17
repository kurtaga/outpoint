#pragma once

#include <cstdint>

#include <webgpu/webgpu_cpp.h>
#include <entt/entt.hpp>

#include "core/Rect.hpp"

namespace engine
{

struct Camera
{
	// Only active cameras will get extracted.
	bool isActive = true;

	// Normalized viewport (0..1).
	core::Rect viewport{ 0.0f, 0.0f, 1.0f, 1.0f };

	// Global render order across all cameras (lower runs first).
	// Determines both cross-target dependencies (offscreen before main)
	// and layering within the same target (background before overlay).
	// Lives here, not on CameraTarget, because it orders cameras globally
	// — not just within a single target.
	int32_t order = 0;
};

// Extracted camera settings.
struct ExtractedCamera
{
	int32_t order = 0;
};

namespace extract
{

void extract_cameras(entt::registry&& mainWorld,
	entt::registry&& renderWorld)
{

}

}

} // namespace engine