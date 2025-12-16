#pragma once

#include <string>

#include <webgpu/webgpu_cpp.h>

namespace renderer
{
    struct SamplerDesc
    {
        wgpu::AddressMode addressMode;
        wgpu::FilterMode filterMode;
        // TODO: think about if label really should be in this descriptor struct,
        // as it is not part of the true identity of the sampler (hashing should ignore it)
        std::string label;
    };

    class Sampler
    {
    public:
        Sampler() = default;

        Sampler(wgpu::Sampler handle, SamplerDesc desc)
            : handle_(handle), desc_(std::move(desc))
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

        // Getters
        wgpu::Sampler handle() const { return handle_; }
        wgpu::AddressMode addressMode() const { return desc_.addressMode; }
        wgpu::FilterMode filterMode() const { return desc_.filterMode; }
        const std::string& label() const { return desc_.label; }

    private:
        wgpu::Sampler handle_{};

        SamplerDesc desc_;
    };
}