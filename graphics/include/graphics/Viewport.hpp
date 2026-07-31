#pragma once

#include <cmath>
#include <cstdint>

#include <glm/glm.hpp>

namespace graphics
{

// Pixel-based viewport for render passes.
// Defines the region of the render target to draw into.
struct Viewport
{
    // WebGPU's setViewport() takes floats,
    // as it's a map in NDC continuous space.
    // Thus use floats (no casting).
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;

    // Create from normalized [0-1] coordinates.
    [[nodiscard]] static Viewport fromNormalized(float nx, float ny, float nw,
    	float nh, std::uint32_t widthPixels, std::uint32_t heightPixels) noexcept
    {
        return {
        	nx * widthPixels,
        	ny * heightPixels,
            nw * widthPixels,
        	nh * heightPixels
        };
    }

    // Create full sized viewport.
    [[nodiscard]] static Viewport fromFull(std::uint32_t widthPixels,
        std::uint32_t heightPixels) noexcept
    {
        return fromNormalized(0.0f, 0.0f, 1.0f, 1.0f,
        	widthPixels, heightPixels);
    }

    [[nodiscard]] float aspectRatio() const noexcept
    {
        return height > 0.0f ? width / height : 1.0f;
    }

    // No drawable area (e.g. a minimized window).
    [[nodiscard]] bool isEmpty() const noexcept
    {
        return width <= 0.0f || height <= 0.0f;
    }

	// TODO: rethink this and make better API or comments explaining,
	// this float (continuous) vs std::uint32_t (pixels) distinction.
    // Rounded integer dimensions (for sizing textures).
    [[nodiscard]] std::uint32_t widthPixels() const noexcept
    {
        return static_cast<std::uint32_t>(std::round(width));
    }

    [[nodiscard]] std::uint32_t heightPixels() const noexcept
    {
        return static_cast<std::uint32_t>(std::round(height));
    }

    [[nodiscard]] bool containsPixel(float px, float py) const noexcept
    {
        return px >= x && px < x + width &&
        	py >= y && py < y + height;
    }

    // Pixel to a fraction within this viewport, in [0, 1].
    [[nodiscard]] glm::vec2 toNormalizedPixel(float px, float py) const noexcept
    {
        return { (px - x) / width, (py - y) / height };
    }
};

} // namespace graphics