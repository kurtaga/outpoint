#pragma once

#include <webgpu/webgpu_cpp.h>

#include <glm/glm.hpp>

#include "rrc/Representation.hpp"
#include "renderer/Buffer.hpp"

namespace resources
{
	struct BufferGpu : rrc::Representation
	{
		renderer::Buffer buffer;

		const char* name() const override { return "BufferGpu"; }
	};

	struct PointCloudGpu : public BufferGpu
	{
		size_t count = 0;

		const char* name() const override { return "PointCloudGpu"; }
	};


    struct CameraData {
        glm::mat4 view;           // 64B
        glm::mat4 proj;           // 64B
        glm::mat4 viewProjection; // 64B
        glm::vec2 focal;          // 8B
        glm::vec2 viewport;       // 8B
        alignas(16) glm::vec3 position;

        CameraData(
            const glm::mat4& v,
            const glm::mat4& p,
            const glm::mat4& vp,
            const glm::vec2& viewport_,
            const glm::vec2& focal_,
            const glm::vec3& pos)
            :
            view(v),
            proj(p),
            viewProjection(vp),
            viewport(viewport_),
            focal(focal_),
            position(pos)
        {
        }
    };

    struct CameraCpu : public rrc::Representation
    {

        CameraData data;

        CameraCpu() = default;

        CameraCpu(
            const glm::mat4& v,
            const glm::mat4& p,
            const glm::mat4& vp,
            const glm::vec2& viewport,
            const glm::vec2& focal,
            const glm::vec3& pos)
            : data(v, p, vp, viewport, focal, pos)
        {
        }

        const char* name() const override { return "CameraCpu"; }
    };
    //static_assert(sizeof(CameraCpu) == 12, "CameraCpu must match WGSL layout");
}