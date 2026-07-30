#pragma once

#include <cstdint>

namespace ui
{

// The entire UI is built from exactly these four colours — nothing else.
namespace palette
{

constexpr uint32_t DARK_BLACK = 0x0A0A0B;  // window clear, gutters, input boxes
constexpr uint32_t LIGHT_BLACK = 0x111113; // panel backgrounds
// One more step up, keeping the dark->light ratio (x1.70 R/G, x1.73 B).
// Reserved for future use — not assigned to anything yet.
constexpr uint32_t LIGHTER_BLACK = 0x1D1D21;
constexpr uint32_t GRAY = 0x8A8A92;        // muted labels
constexpr uint32_t WHITE = 0xFFFFFF;       // values + primary text

} // namespace palette

} // namespace ui
