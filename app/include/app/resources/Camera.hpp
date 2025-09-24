#pragma once

#include <filesystem>

#include "rrc/Resource.hpp"
#include "core/Gaussian.hpp"
#include "core/SplatReader.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/Buffer.hpp"

namespace app
{
    struct CameraUniform
    {
        glm::mat4 view;           // 0–63
        glm::mat4 proj;           // 64–127
        glm::mat4 viewProjection; // 128–191

        glm::vec2 viewport;       // 192–199
        glm::vec2 focal;          // 200–207

        glm::vec3 translation;    // 208–219, padded to 224
        float _padding;           // explicit pad to make struct size multiple of 16
    };
    static_assert(sizeof(CameraUniform) % 16 == 0);

    struct CameraGpu
    {
        renderer::Buffer buffer;
        wgpu::BufferUsage usage =
            wgpu::BufferUsage::Uniform | wgpu::BufferUsage::CopyDst;
    };

    class Camera : public rrc::Resource<CameraUniform, CameraGpu>
    {
    public:
        //using State = CameraState;
        using Uniform = CameraUniform;
        using Gpu = CameraGpu;

        Camera()
        {
            create<Uniform>();
        }
    };
}

namespace rrc
{
    template<>
    struct ResourcePolicy <app::Camera>
    {
        using cache = No;
    };
}

namespace app
{
    inline void convert(const CameraUniform& from, CameraGpu& to,
        renderer::Allocator& allocator)
    {
        std::cout << from.translation.x << " " << from.translation.y << " " << from.translation.z << std::endl;
        if (!to.buffer)
        {
            to.buffer = allocator.createBuffer(sizeof(CameraUniform), to.usage);
        }

        allocator.writeBuffer(to.buffer, &from, sizeof(CameraUniform));
    }
}