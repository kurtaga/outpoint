#pragma once

#include <utility>

#include "core/Codes.hpp"

namespace core
{
    class KeyboardState
    {
    public:   
        // Events
        void onKeyEvent(codes::Key key, codes::Action action);

        // Getters
        bool isKeyPressed(codes::Key key) const;

    private:
        static constexpr uint16_t kMaxKeys = 512;
        bool keyStates_[kMaxKeys] = { false };
    };

    // Pointer generalizes mouse, touch, pen, etc.
    class PointerState
    {
    public:
        // Events
        void onButtonEvent(codes::MouseButton mouseButton, codes::Action action);
        void onMoveEvent(double x, double y);
        void onScrollEvent(double dx, double dy);

        // Getters
        bool isButtonPressed(codes::MouseButton mouseButton) const;
        std::pair<double, double> getPosition() const { return { x_, y_ }; }

    private:
        static constexpr uint8_t kMaxButtons = 8;
        bool buttonStates_[kMaxButtons] = { false };

        double x_ = 0.0;
        double y_ = 0.0;
    };

    class InputState
    {
    public:
        InputState() = default;
        ~InputState() = default;

        // Events
        void onKeyEvent(codes::Key key, codes::Action action) { keyboardState_.onKeyEvent(key, action); }
        void onPointerButtonEvent(codes::MouseButton mouseButton, codes::Action action) { pointerState_.onButtonEvent(mouseButton, action); }
        void onPointerMoveEvent(double x, double y) { pointerState_.onMoveEvent(x, y); }
        void onScrollEvent(double dx, double dy) { pointerState_.onScrollEvent(dx, dy); }

        // Getters
        bool isKeyPressed(codes::Key key) const { return keyboardState_.isKeyPressed(key); }
        bool isPointerButtonPressed(codes::MouseButton mouseButton) const { return pointerState_.isButtonPressed(mouseButton); }
        std::pair<double, double> getPointerPosition() const { return pointerState_.getPosition(); }

    private:
        KeyboardState keyboardState_;
        PointerState pointerState_;
    };

}