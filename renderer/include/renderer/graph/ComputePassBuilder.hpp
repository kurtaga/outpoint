#pragma once

#include <webgpu/webgpu_cpp.h>

#include <string>
#include <filesystem>

#include "core/Utils.hpp"
#include "renderer/graph/ComputePass.hpp"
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
            core::ensure_size(pipelineDesc_.layout.bindGroups, groupIndex + 1);

            if (isDynamic)
            {
                std::monostate;
            }
            auto& bindGroupLayout = pipelineDesc_.layout.bindGroups[groupIndex];

            BindGroupLayoutEntry entry{};
            entry.index = index;
            entry.visibility = wgpu::ShaderStage::Compute;
            entry.desc = BufferEntryDesc{ type, isDynamic };

            bindGroupLayout.entries.push_back(entry);

            return *this;
        }

        ComputePassBuilder& layout(uint32_t groupIndex, uint32_t index,
            wgpu::TextureSampleType sampleType,
            wgpu::TextureViewDimension viewDimension = wgpu::TextureViewDimension::e2D,
            bool multisampled = false)
        {
            core::ensure_size(pipelineDesc_.layout.bindGroups, groupIndex + 1);

            auto& bindGroupLayout = pipelineDesc_.layout.bindGroups[groupIndex];

            BindGroupLayoutEntry entry{};
            entry.index = index;
            entry.visibility = wgpu::ShaderStage::Compute;
            entry.desc = TextureEntryDesc{ sampleType, viewDimension, multisampled };

            bindGroupLayout.entries.push_back(entry);

            return *this;
        }

        ComputePassBuilder& layout(uint32_t groupIndex, uint32_t index,
            wgpu::SamplerBindingType type)
        {
            core::ensure_size(pipelineDesc_.layout.bindGroups, groupIndex + 1);

            auto& bindGroupLayout = pipelineDesc_.layout.bindGroups[groupIndex];

            BindGroupLayoutEntry entry{};
            entry.index = index;
            entry.visibility = wgpu::ShaderStage::Compute;
            entry.desc = SamplerEntryDesc{ type };

            bindGroupLayout.entries.push_back(entry);

            return *this;
        }

        ComputePassBuilder& implement(ComputePass::Callback callback)
        {
            callback_ = std::move(callback);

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
