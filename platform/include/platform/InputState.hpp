#pragma once

#include <bitset>
#include <cstdint>
#include <utility>

#include "platform/detail/KeyboardState.hpp"
#include "platform/detail/PointerState.hpp"
#include "platform/InputCodes.hpp"

namespace platform
{

// Combined input state for keyboard and pointer.
// Owned by Window, updated via platform callbacks.
class InputState
{
public:
    // Call at start of frame before polling events.
    void beginFrame()
    {
        keyboard_.beginFrame();
        pointer_.beginFrame();
    }

    // Getters
    [[nodiscard]] KeyboardState& keyboard() noexcept
        { return keyboard_; }
    [[nodiscard]] const KeyboardState& keyboard() const noexcept
        { return keyboard_; }
    [[nodiscard]] PointerState& pointer() noexcept
        { return pointer_; }
    [[nodiscard]] const PointerState& pointer() const noexcept
        { return pointer_; }

private:
    KeyboardState keyboard_;
    PointerState pointer_;
};

} // namespace platform
