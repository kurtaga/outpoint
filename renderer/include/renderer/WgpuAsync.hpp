#pragma once

#include <string>
#include <functional>
#include <stdexcept>

#include <webgpu/webgpu_cpp.h>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
#endif

namespace renderer
{

namespace async
{

// TODO: document and improve these functions.

// Instance based await.
// Use this when async operation conceptually belongs to the Instance
// (e.g. requestAdapter, requestDevice).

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

    // TODO: burns CPU.
    while (!state.done)
    {
#ifdef __EMSCRIPTEN__
        emscripten_sleep(0);
#else
        instance.ProcessEvents();
#endif
    }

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
#ifdef __EMSCRIPTEN__
        emscripten_sleep(0);
#else
        instance.ProcessEvents();
#endif
    }

    if (!state.error.empty())
    {
        throw std::runtime_error("WebGPU async failed: " + state.error);
    }

    return state.result;
}

// Device based await.
// Use this when the async operation belongs to Device (e.g. buffer's MapAsync).
// TODO: don't use AllowProcessEvents when calling but AllowSpontaneous (also enforce it)?

template<typename Status>
inline void wgpu_await(wgpu::Device& device,
    std::function<void(void(*)(Status, wgpu::StringView, void*), void*)> startAsync)
{
    struct State
    {
        bool done = false;
        std::string error{};
    };

    auto callback = [](Status status, wgpu::StringView message, void* userdata)
    {
        auto* state = static_cast<State*>(userdata);
        if (status != Status::Success)
        {
            state->error = message.data ? message.data : "Unknown async failure";
        }
        state->done = true;
    };

    State state;
    startAsync(callback, &state);

    while (!state.done)
    {
#ifdef __EMSCRIPTEN__
        emscripten_sleep(0);
#else
        device.Tick();
#endif
    }

    if (!state.error.empty())
    {
        throw std::runtime_error("WebGPU async failed: " + state.error);
    }
}

// Result-returning version
template<typename Result, typename Status>
inline Result wgpu_await(wgpu::Device& device,
    std::function<void(void(*)(Status, Result, wgpu::StringView, void*), void*)> startAsync)
{
    struct State
    {
        Result result{};
        bool done = false;
        std::string error{};
    };

    auto callback = [](Status status, Result value, wgpu::StringView message, void* userdata)
    {
        State* state = static_cast<State*>(userdata);
        if (status != Status::Success)
        {
            state->error = message.data ? message.data : "Unknown async failure";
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
#ifdef __EMSCRIPTEN__
        emscripten_sleep(0);
#else
        device.Tick();
#endif
    }

    if (!state.error.empty())
    {
        throw std::runtime_error("WebGPU async failed: " + state.error);
    }

    return state.result;
}

} // namespace async

} // namespace renderer