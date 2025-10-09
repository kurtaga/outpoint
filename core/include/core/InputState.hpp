#pragma once

#include <utility>

#include "core/InputCodes.hpp"

namespace core
{
    class KeyboardState
    {
    public:   
        // Events
        void onKeyEvent(Key key, Action action);

        // Getters
        bool isKeyPressed(Key key) const;

    private:
        static constexpr uint16_t kMaxKeys = 512;
        bool keyStates_[kMaxKeys] = { false };
    };

    // Pointer generalizes mouse, touch, pen, etc.
    class PointerState
    {
    public:

        void reset()
        {
            scrollX_ = 0.0;
            scrollY_ = 0.0;
        }

        // Events
        void onButtonEvent(MouseButton mouseButton, Action action);
        void onMoveEvent(double x, double y);
        void onScrollEvent(double dx, double dy);

        // Getters
        bool isButtonPressed(MouseButton mouseButton) const;
        std::pair<double, double> position() const { return { x_, y_ }; }
        std::pair<double, double> scrollDelta() const { return { scrollX_, scrollY_ }; }

    private:
        static constexpr uint8_t kMaxButtons = 8;
        bool buttonStates_[kMaxButtons] = { false };

        double x_ = 0.0;
        double y_ = 0.0;

        double scrollX_ = 0.0;
        double scrollY_ = 0.0;
    };

    class InputState
    {
    public:
        InputState() = default;
        ~InputState() = default;

        void reset()
        {
            pointerState_.reset();
        }

        // Events
        void onKeyEvent(Key key, Action action);
        void onPointerButtonEvent(MouseButton mouseButton, Action action);
        void onPointerMoveEvent(double x, double y);
        void onScrollEvent(double dx, double dy);

        // Queries
        bool isKeyPressed(Key key) const;
        bool isPointerButtonPressed(MouseButton mouseButton) const;
        std::pair<double, double> pointerPosition() const;
        std::pair<double, double> pointerScrollDelta() const { return pointerState_.scrollDelta(); }

    private:
        KeyboardState keyboardState_;
        PointerState pointerState_;
    };

}