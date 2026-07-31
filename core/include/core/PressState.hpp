#pragma once

#include <cstddef>
#include <array>

namespace core
{

template<typename InputType, std::size_t Count>
class PressState
{
public:
    void press(InputType input)
    {
        auto i = index(input);
        if (!pressed_[i])
        {
            justPressed_[i] = true;
        }
        pressed_[i] = true;
    }

    void release(InputType input)
    {
        auto i = index(input);
        pressed_[i] = false;
        justReleased_[i] = true;
    }

    void clear()
    {
        justPressed_.fill(false);
        justReleased_.fill(false);
    }

    bool isPressed(InputType input) const { return pressed_[index(input)]; }

    bool isJustPressed(InputType input) const
        { return justPressed_[index(input)]; }

    bool isJustReleased(InputType input) const
        { return justReleased_[index(input)]; }

private:
    static std::size_t index(InputType input) { return static_cast<std::size_t>(input); }

    std::array<bool, Count> pressed_{};
    std::array<bool, Count> justPressed_{};
    std::array<bool, Count> justReleased_{};
};

} // namespace engine