#pragma once

#include <string>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
    class Sampler
    {
    public:
        Sampler() = default;

        Sampler(wgpu::Sampler handle, std::string label = {})
            : handle_(handle), label_(std::move(label))
        {
        }

        // Delete copy constructor
        Sampler(const Sampler&) = delete;

        // Delete copy assignment
        Sampler& operator=(const Sampler&) = delete;

        Sampler(Sampler&&) = default;

        Sampler& operator=(Sampler&&) = default;

        ~Sampler()
        {
            handle_ = nullptr;
        }

        wgpu::Sampler handle() const { return handle_; }

    private:
        wgpu::Sampler handle_{};
        std::string label_;
    };
}