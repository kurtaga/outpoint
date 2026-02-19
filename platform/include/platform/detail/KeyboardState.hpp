#pragma once

#include <cstddef>
#include <bitset>
#include <cassert>

#include "platform/InputCodes.hpp"

namespace platform
{

// Per-frame snapshot of keyboard state.
class KeyboardState
{
public:
    void beginFrame();

    void setKey(Key key, bool down);

    // Accessors
    [[nodiscard]] bool isDown(Key key) const noexcept;
    [[nodiscard]] bool isPressed(Key key) const noexcept;
    [[nodiscard]] bool isReleased(Key key) const noexcept;

private:
    std::bitset<KeyCount> current_;
    std::bitset<KeyCount> previous_;
};

} // namespace platform