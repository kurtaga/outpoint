#pragma once

#include <cstdint>

#include <webgpu/webgpu_cpp.h>
#include <glm/glm.hpp>

#include "rrc/Representation.hpp"
#include "renderer/Buffer.hpp"
#include "core/Camera.hpp"

namespace rc
{
    struct BitonicParams
    {
        uint32_t n;
        uint32_t k;
        uint32_t j;
        uint32_t dir;
    };

    struct BitonicParamsCpu : public rrc::Representation
    {
        BitonicParams params;

        BitonicParamsCpu() = default;

        BitonicParamsCpu(uint32_t n, uint32_t k, uint32_t j, uint32_t dir)
            : params(n, k, j, dir)
        {
        }

        const char* name() const override { return "BitonicParamsCpu"; }
    };
}