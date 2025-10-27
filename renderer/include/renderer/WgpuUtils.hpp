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
}