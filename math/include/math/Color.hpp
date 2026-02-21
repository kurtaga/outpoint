#pragma once

#include <cstdint>

namespace math
{

struct Color
{
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;

    static constexpr Color fromHex(uint32_t rgb)
    {
        return {
            .r = ((rgb >> 16) & 0xFF) / 255.0f,
            .g = ((rgb >>  8) & 0xFF) / 255.0f,
            .b = ((rgb >>  0) & 0xFF) / 255.0f
        };
    }

    static constexpr Color fromHexa(uint32_t rgba)
    {
        return {
            .r = ((rgba >> 24) & 0xFF) / 255.0f,
            .g = ((rgba >> 16) & 0xFF) / 255.0f,
            .b = ((rgba >>  8) & 0xFF) / 255.0f,
            .a = ((rgba >>  0) & 0xFF) / 255.0f
        };
    }
};

} // namespace math