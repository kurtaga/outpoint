#pragma once

#include <algorithm>
#include <cstdint>

namespace math
{

struct Color
{
    float r = 0.0f;
    float g = 0.0f;
    float b = 0.0f;
    float a = 1.0f;

    // Construct from 0..255 channels.
    static constexpr Color fromRgb(uint8_t r, uint8_t g, uint8_t b)
    {
        return { r / 255.0f, g / 255.0f, b / 255.0f, 1.0f };
    }

    static constexpr Color fromRgba(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
    {
        return { r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f };
    }

    static constexpr Color fromHex(uint32_t hex)
    {
        return fromRgb(
        	static_cast<uint8_t>((hex >> 16) & 0xFF),
            static_cast<uint8_t>((hex >>  8) & 0xFF),
            static_cast<uint8_t>((hex >>  0) & 0xFF));
    }

	static constexpr Color fromHexa(uint32_t hexa)
    {
    	return fromRgba(
    		static_cast<uint8_t>((hexa >> 24) & 0xFF),
    		static_cast<uint8_t>((hexa >> 16) & 0xFF),
			static_cast<uint8_t>((hexa >>  8) & 0xFF),
			static_cast<uint8_t>((hexa >>  0) & 0xFF));
    }

    [[nodiscard]] constexpr uint32_t pack() const
    {
        return static_cast<uint32_t>(toByte(r))
             | static_cast<uint32_t>(toByte(g)) << 8
             | static_cast<uint32_t>(toByte(b)) << 16
             | static_cast<uint32_t>(toByte(a)) << 24;
    }

    static constexpr Color unpack(uint32_t packed)
    {
        return { toFloat(packed), toFloat(packed >> 8),
                 toFloat(packed >> 16), toFloat(packed >> 24) };
    }

private:
    // Low 8 bits (0..255) to 0..1 float.
    static constexpr float toFloat(uint32_t bits)
    {
        return (bits & 0xFF) / 255.0f;
    }

    // 0..1 float to 0..255 byte.
    static constexpr uint8_t toByte(float f)
    {
        float clamped = std::clamp(f, 0.0f, 1.0f);

        // + 0.5f makes the cast round instead of truncate.
        return static_cast<uint8_t>(clamped * 255.0f + 0.5f);
    }
};

} // namespace math
