#include "core/InputState.hpp"

#include <iostream>
#include <utility>

namespace core
{
    void KeyboardState::onKeyEvent(codes::Key key, codes::Action action)
    {
        uint16_t keyIndex = static_cast<uint16_t>(key);
        if (keyIndex >= kMaxKeys) 
        {
            return;
        }

        switch (action)
        {
        case codes::Action::Press:
			//std::cout << "Key Pressed: " << static_cast<int>(key) << std::endl;
            keyStates_[keyIndex] = true;
            break;
        case codes::Action::Release:
            //std::cout << "Key Released: " << static_cast<int>(key) << std::endl;
            keyStates_[keyIndex] = false;
            break;
        default:
            break;
        }
    }

    bool KeyboardState::isKeyPressed(codes::Key key) const
    {
        uint16_t keyIndex = static_cast<uint16_t>(key);
        if (keyIndex >= kMaxKeys)
        {
            return false;
        }

        return keyStates_[keyIndex];
    }

    void PointerState::onButtonEvent(codes::MouseButton mouseButton, codes::Action action)
    {
        uint8_t buttonIndex = static_cast<uint8_t>(mouseButton);
        if (buttonIndex >= kMaxButtons)
        {
            return;
        }

        switch (action) {
        case codes::Action::Press:
			//std::cout << "Mouse Button Pressed: " << static_cast<int>(mouseButton) << std::endl;
            buttonStates_[buttonIndex] = true;
            break;
        case codes::Action::Release:
			//std::cout << "Mouse Button Released: " << static_cast<int>(mouseButton) << std::endl;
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
		//std::cout << "Mouse Position: (" << x_ << ", " << y_ << ")" << std::endl;
    }

    void PointerState::onScrollEvent(double dx, double dy)
    {
        // For now, you can extend this to store scroll offsets if needed
        // e.g., scrollX_ += dx; scrollY_ += dy;
		//std::cout << "Scroll Event: (" << dx << ", " << dy << ")" << std::endl;
    }

    bool PointerState::isButtonPressed(codes::MouseButton mouseButton) const
    {
        uint8_t buttonIndex = static_cast<uint8_t>(mouseButton);
        if (buttonIndex >= kMaxButtons)
        {
            return false;
        }

        return buttonStates_[buttonIndex];
    }
}