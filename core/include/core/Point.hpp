#pragma once

#include <cstdint>

namespace core
{
    struct Point
    {
        float x, y, z;
        //float padding_;
        uint32_t rgba;

        Point() = default;
        Point(float X, float Y, float Z, uint32_t RGBA) : x(X), y(Y), z(Z), rgba(RGBA) {}
    };

}