#pragma once

#include <string>
#include <functional>
#include <stdexcept>
#include <cstdint>

#include <webgpu/webgpu_cpp.h>


namespace renderer
{
    template<typename Status>
    inline void wgpu_await(wgpu::Instance& instance,
        std::function<void(void(*)(Status, const char*, void*), void*)> startAsync)
    {
        struct State
        {
            bool done = false;
            std::string error{};
        };

        auto callback = [](Status status, const char* message, void* userdata)
            {
                auto* state = static_cast<State*>(userdata);
                if (status != Status::Success)
                {
                    state->error = message ? message : "Unknown async failure";
                }

                state->done = true;
            };

        State state;
        startAsync(callback, &state);

        while (!state.done)
            instance.ProcessEvents();

        if (!state.error.empty())
        {
            throw std::runtime_error("WebGPU async failed: " + state.error);
        }
    }

    template<typename Result, typename Status>
    inline Result wgpu_await(wgpu::Instance& instance,
        std::function<void(void(*)(Status, Result, const char*, void*), void*)> startAsync)
    {
        struct State
        {
            Result result{};
            bool done = false;
            std::string error{};
        };

        auto callback = [](Status status, Result value, const char* message, void* userdata)
            {
                State* state = static_cast<State*>(userdata);
                if (status != Status::Success)
                {
                    state->error = message ? message : "Unknown async failure";
                }
                else
                {
                    state->result = value;
                }
                state->done = true;
            };

        State state;
        startAsync(callback, &state);

        while (!state.done)
        {
            instance.ProcessEvents();
        }

        if (!state.error.empty())
        {
            throw std::runtime_error("WebGPU async failed: " + state.error);
        }

        return state.result;
    }

    inline uint32_t vertex_format_size(wgpu::VertexFormat format)
    {
        switch (format) {
        case wgpu::VertexFormat::Uint8x2:
            return 2;
        case wgpu::VertexFormat::Uint8x4:
            return 4;
        case wgpu::VertexFormat::Sint8x2:
            return 2;
        case wgpu::VertexFormat::Sint8x4:
            return 4;
        case wgpu::VertexFormat::Unorm8x2:
            return 2;
        case wgpu::VertexFormat::Unorm8x4:
            return 4;
        case wgpu::VertexFormat::Snorm8x2:
            return 2;
        case wgpu::VertexFormat::Snorm8x4:
            return 4;

        case wgpu::VertexFormat::Uint16x2:
            return 4;
        case wgpu::VertexFormat::Uint16x4:
            return 8;
        case wgpu::VertexFormat::Sint16x2:
            return 4;
        case wgpu::VertexFormat::Sint16x4:
            return 8;
        case wgpu::VertexFormat::Unorm16x2:
            return 4;
        case wgpu::VertexFormat::Unorm16x4:
            return 8;
        case wgpu::VertexFormat::Snorm16x2:
            return 4;
        case wgpu::VertexFormat::Snorm16x4:
            return 8;

        case wgpu::VertexFormat::Float16x2:
            return 4;
        case wgpu::VertexFormat::Float16x4:
            return 8;

        case wgpu::VertexFormat::Float32:
            return 4;
        case wgpu::VertexFormat::Float32x2:
            return 8;
        case wgpu::VertexFormat::Float32x3:
            return 12;
        case wgpu::VertexFormat::Float32x4:
            return 16;

        case wgpu::VertexFormat::Uint32:
            return 4;
        case wgpu::VertexFormat::Uint32x2:
            return 8;
        case wgpu::VertexFormat::Uint32x3:
            return 12;
        case wgpu::VertexFormat::Uint32x4:
            return 16;

        case wgpu::VertexFormat::Sint32:
            return 4;
        case wgpu::VertexFormat::Sint32x2:
            return 8;
        case wgpu::VertexFormat::Sint32x3:
            return 12;
        case wgpu::VertexFormat::Sint32x4:
            return 16;

        default:
            throw std::runtime_error("Unsupported VertexFormat");
        }
    }
}