#pragma once

#include <bitset>
#include <utility>

#include "platform/InputCodes.hpp"

namespace platform
{

// Per-frame snapshot of pointer (mouse) state.
class PointerState
{
public:
    void beginFrame() noexcept;

    void setButton(MouseButton button, bool down) noexcept;

    void setPosition(double x, double y) noexcept;

    void addScroll(double dx, double dy) noexcept;

    // Accessors
    [[nodiscard]] bool isDown(MouseButton button) const noexcept;
    [[nodiscard]] bool isPressed(MouseButton button) const noexcept;
    [[nodiscard]] bool isReleased(MouseButton button) const noexcept;

    // Getters
    [[nodiscard]] std::pair<double, double> position() const noexcept;
    [[nodiscard]] std::pair<double, double> positionDelta() const noexcept;
    [[nodiscard]] std::pair<double, double> scrollDelta() const noexcept;

private:
    std::bitset<MouseButtonCount> currentButtons_;
    std::bitset<MouseButtonCount> previousButtons_;

    double currentX_ = 0.0;
    double currentY_ = 0.0;
    double previousX_ = 0.0;
    double previousY_ = 0.0;

    double scrollDeltaX_ = 0.0;
    double scrollDeltaY_ = 0.0;
};

} // namespace platform
