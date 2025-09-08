#pragma once

#include <memory>
#include <string>
#include <typeindex>
#include <concepts>

#include "renderer/Pass.hpp"

namespace renderer
{
	class RenderGraph;
    class Device;

    class PassBuilder
    {
    public:
        template <typename T>
        PassBuilder& read(std::string name)
        {
            return read(name, typeid(T));
        }

        PassBuilder& read(std::string name, std::type_index type);

        template <typename T>
        PassBuilder& write(std::string name)
        {
            return write(name, typeid(T));
        }

        PassBuilder& write(std::string name, std::type_index type);

        // Bind bind groups
        template <typename T>
        PassBuilder& bind(uint32_t group, uint32_t index, const std::string& name)
        {
            PassBinding binding{ index, ResourceId{name, typeid(T)}};

            if (group >= pass_->bindings().bindGroups.size())
            {
                pass_->bindings().bindGroups.resize(group + 1);
            }
            pass_->bindings().bindGroups[group].push_back(binding);

            return *this;
        }

        PassBuilder& bindLayout(uint32_t group, uint32_t index,
            wgpu::ShaderStage visibility, wgpu::BufferBindingType type);

        virtual PassBuilder& build(Device& device) = 0;

        virtual PipelineDesc& pipelineDescriptor() = 0;

    protected:
        PassBuilder(RenderGraph& renderGraph);

        virtual ~PassBuilder() = default; // keep polymorphic

        RenderGraph& renderGraph_;
        Pass* pass_ = nullptr;
    };
}