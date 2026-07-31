#pragma once

#include <cstdint>
#include <cstddef>

namespace platform
{

// TODO: InputCodes file possibly belongs in core module,
// as ui module might want to use it without depending on platform.

// NOTE: physical keyboard key, which is layout-independent.
enum class Key : std::uint16_t
{
    Unknown = 0,

    // Letters
    A, B, C, D, E, F, G, H, I, J, K, L, M,
    N, O, P, Q, R, S, T, U, V, W, X, Y, Z,

    // Numbers
    Num0, Num1, Num2, Num3, Num4,
    Num5, Num6, Num7, Num8, Num9,

    // Function keys
    F1, F2, F3, F4, F5, F6,
    F7, F8, F9, F10, F11, F12,

    // Modifiers
    LeftShift, RightShift,
    LeftControl, RightControl,
    LeftAlt, RightAlt,

    // Navigation
    Up, Down, Left, Right,
    Home, End, PageUp, PageDown,
    Insert, Delete,

    // Common
    Space, Enter, Escape, Tab, Backspace,

    Count
};

inline constexpr std::size_t KeyCount = static_cast<std::size_t>(Key::Count);

enum class MouseButton : std::uint8_t
{
    Unknown = 0,
    Left,
    Right,
    Middle,
    Button4,
    Button5,

    Count
};

inline constexpr std::size_t MouseButtonCount = static_cast<std::size_t>(MouseButton::Count);

enum class Action : std::uint8_t
{
    Unknown = 0,
    Release,
    Press,
    Repeat
};

} // namespace platform