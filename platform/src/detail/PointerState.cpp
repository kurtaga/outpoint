#include "platform/detail/PointerState.hpp"

#include <cassert>

namespace platform
{

void PointerState::beginFrame() noexcept
{
    previousButtons_ = currentButtons_;
    previousX_ = currentX_;
    previousY_ = currentY_;

    scrollDeltaX_ = 0.0;
    scrollDeltaY_ = 0.0;
}

void PointerState::setButton(MouseButton button, bool down) noexcept
{
    const size_t i = static_cast<size_t>(button);

    assert(i < MouseButtonCount);

    currentButtons_.set(i, down);
}

void PointerState::setPosition(double x, double y) noexcept
{
    currentX_ = x;
    currentY_ = y;
}

void PointerState::addScroll(double dx, double dy) noexcept
{
    scrollDeltaX_ += dx;
    scrollDeltaY_ += dy;
}

bool PointerState::isDown(MouseButton button) const noexcept
{
    const size_t i = static_cast<size_t>(button);

    assert(i < MouseButtonCount);

    return currentButtons_.test(i);
}

bool PointerState::isPressed(MouseButton button) const noexcept
{
    const size_t i = static_cast<size_t>(button);

    assert(i < MouseButtonCount);

    return currentButtons_.test(i) && !previousButtons_.test(i);
}

bool PointerState::isReleased(MouseButton button) const noexcept
{
    const size_t i = static_cast<size_t>(button);

    assert(i < MouseButtonCount);

    return !currentButtons_.test(i) && previousButtons_.test(i);
}

std::pair<double, double> PointerState::position() const noexcept
{
    return { currentX_, currentY_ };
}

std::pair<double, double> PointerState::positionDelta() const noexcept
{
    return { currentX_ - previousX_, currentY_ - previousY_ };
}

std::pair<double, double> PointerState::scrollDelta() const noexcept
{
    return { scrollDeltaX_, scrollDeltaY_ };
}

} // namespace platform
