#include "core/InputState.hpp"

#include <iostream>
#include <utility>

namespace core
{
    void KeyboardState::onKeyEvent(Key key, Action action)
    {
        uint16_t keyIndex = static_cast<uint16_t>(key);
        if (keyIndex >= kMaxKeys) 
        {
            return;
        }

        switch (action)
        {
        case Action::Press:
            keyStates_[keyIndex] = true;
            break;
        case Action::Release:
            keyStates_[keyIndex] = false;
            break;
        default:
            break;
        }
    }

    bool KeyboardState::isKeyPressed(Key key) const
    {
        uint16_t keyIndex = static_cast<uint16_t>(key);

        if (keyIndex >= kMaxKeys)
        {
            return false;
        }

        return keyStates_[keyIndex];
    }

    void PointerState::onButtonEvent(MouseButton mouseButton, Action action)
    {
        uint8_t buttonIndex = static_cast<uint8_t>(mouseButton);

        if (buttonIndex >= kMaxButtons)
        {
            return;
        }

        switch (action) {
        case Action::Press:
            buttonStates_[buttonIndex] = true;
            break;
        case Action::Release:
            buttonStates_[buttonIndex] = false;
            break;
        default:
            break;
        }
    }

    void PointerState::onMoveEvent(double x, double y)
    {
        x_ = x;
        y_ = y;
    }

    void PointerState::onScrollEvent(double dx, double dy)
    {
        scrollX_ += dx;
        scrollY_ += dy;
    }

    bool PointerState::isButtonPressed(MouseButton mouseButton) const
    {
        uint8_t buttonIndex = static_cast<uint8_t>(mouseButton);

        if (buttonIndex >= kMaxButtons)
        {
            return false;
        }

        return buttonStates_[buttonIndex];
    }

    void InputState::onKeyEvent(Key key, Action action)
    {
        keyboardState_.onKeyEvent(key, action);
    }

    void InputState::onPointerButtonEvent(MouseButton mouseButton, Action action)
    {
        pointerState_.onButtonEvent(mouseButton, action);
    }

    void InputState::onPointerMoveEvent(double x, double y)
    {
        pointerState_.onMoveEvent(x, y);
    }

    void InputState::onScrollEvent(double dx, double dy)
    {
        pointerState_.onScrollEvent(dx, dy);
    }

    bool InputState::isKeyPressed(Key key) const
    {
        return keyboardState_.isKeyPressed(key);
    }

    bool InputState::isPointerButtonPressed(MouseButton mouseButton) const
    {
        return pointerState_.isButtonPressed(mouseButton);
    }

    std::pair<double, double> InputState::pointerPosition() const
    {
        return pointerState_.position();
    }
}