#pragma once

#include <webgpu/webgpu_cpp.h>

#include <string>
#include <filesystem>

#include "core/Utils.hpp"
#include "renderer/ComputePass.hpp"
#include "renderer/ComputePipeline.hpp"

namespace renderer
{
    class ComputePassBuilder
    {
    public:
        explicit ComputePassBuilder(std::string name)
            : name_(std::move(name))
        {
        }

        ComputePassBuilder& shader(std::filesystem::path path, std::string entry)
        {
            pipelineDesc_.shader = { std::move(path), std::move(entry) };

            return *this;
        }

        ComputePassBuilder& layout(uint32_t groupIndex, uint32_t index,
            wgpu::BufferBindingType type, bool isDynamic = false)
        {
            core::ensure_size(pipelineDesc_.layout.bindGroupLayouts, groupIndex + 1);

            if (isDynamic)
            {
                std::monostate;
            }
            auto& bindGroupLayout = pipelineDesc_.layout.bindGroupLayouts[groupIndex];

            bindGroupLayout.bindGroupLayoutEntries.push_back({
                .index = index,
                .visibility = wgpu::ShaderStage::Compute,
                .type = type,
                .isDynamic = isDynamic
                });

            return *this;
        }

        ComputePassBuilder& implement(ComputePass::Callback cb)
        {
            callback_ = std::move(cb);

            return *this;
        }

        ComputePass build() const
        {
            return ComputePass{ name_, pipelineDesc_, callback_ };
        }

    private:
        std::string name_;

        ComputePipelineDesc pipelineDesc_;

        ComputePass::Callback callback_;
    };
}
