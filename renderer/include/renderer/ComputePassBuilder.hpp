#pragma once

#include <string>
#include <filesystem>

#include "renderer/PassBuilder.hpp"
#include "renderer/ComputePipeline.hpp"
#include "renderer/ComputePass.hpp"

namespace renderer
{
    class ComputePassBuilder : public PassBuilder
    {
    public:
        ComputePassBuilder(RenderGraph& renderGraph, std::string name);

        ComputePassBuilder& shader(const std::filesystem::path& path, const std::string& entry);

        ComputePassBuilder& callback(ComputePass::Callback callback);

        ComputePassBuilder& workgroup(uint32_t x, uint32_t y, uint32_t z);
    };
}