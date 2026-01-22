#include "platform/detail/KeyboardState.hpp"

namespace platform
{

void KeyboardState::beginFrame()
{
    previous_ = current_;
}

void KeyboardState::setKey(Key key, bool down)
{
    const size_t i = static_cast<size_t>(key);

    assert(i < KeyCount);

    current_.set(i, down);
}

bool KeyboardState::isDown(Key key) const noexcept
{
    const size_t i = static_cast<size_t>(key);

    assert(i < KeyCount);

    return current_.test(i);
}

bool KeyboardState::isPressed(Key key) const noexcept
{
    const size_t i = static_cast<size_t>(key);

    assert(i < KeyCount);

    return current_.test(i) && !previous_.test(i);
}

bool KeyboardState::isReleased(Key key) const noexcept
{
    const size_t i = static_cast<size_t>(key);

    assert(i < KeyCount);

    return !current_.test(i) && previous_.test(i);
}

} // namespace platform
