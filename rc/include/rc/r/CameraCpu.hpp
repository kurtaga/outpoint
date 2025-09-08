#pragma once

#include <webgpu/webgpu_cpp.h>

#include <glm/glm.hpp>

#include "rrc/Representation.hpp"
#include "renderer/Buffer.hpp"
#include "core/Camera.hpp"

namespace rc
{
    struct CameraCpu : public rrc::Representation
    {

        core::CameraState state;

        CameraCpu() = default;

        CameraCpu(const glm::mat4& v, const glm::mat4& p, const glm::mat4& vp,
            const glm::vec2& viewport, const glm::vec2& focal, const glm::vec3& pos)
            : state(v, p, vp, viewport, focal, pos)
        {
        }

        const char* name() const override { return "CameraCpu"; }
    };
}