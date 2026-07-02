#pragma once

#include <cstddef>
#include <array>

namespace core
{

template<typename T, size_t N>
class ButtonState
{
public:
    void press(T button)
    {
        auto i = index(button);
        if (!pressed_[i])
        {
            justPressed_[i] = true;
        }
        pressed_[i] = true;
    }

    void release(T button)
    {
        auto i = index(button);
        pressed_[i] = false;
        justReleased_[i] = true;
    }

    void clear()
    {
        justPressed_.fill(false);
        justReleased_.fill(false);
    }

    // Accessors
    bool isPressed(T button) const { return pressed_[index(button)]; }

    bool isJustPressed(T button) const
        { return justPressed_[index(button)]; }

    bool isJustReleased(T button) const
        { return justReleased_[index(button)]; }

private:
    static size_t index(T button) { return static_cast<size_t>(button); }

    std::array<bool, N> pressed_{};
    std::array<bool, N> justPressed_{};
    std::array<bool, N> justReleased_{};
};


} // namespace engine