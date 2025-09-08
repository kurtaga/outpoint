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
            Binding binding{ index, ResourceId{name, typeid(T)}};

            if (group >= pass_->bindGroups_.size())
            {
                pass_->bindGroups_.resize(group + 1);
            }
            pass_->bindGroups_[group].push_back(binding);

            return *this;
        }

        PassBuilder& bindLayout(uint32_t group, uint32_t index,
            wgpu::ShaderStage visibility, wgpu::BufferBindingType type);

    protected:
        PassBuilder(RenderGraph& renderGraph);

        virtual ~PassBuilder() = default; // keep polymorphic

        RenderGraph& renderGraph_;
        Pass* pass_ = nullptr;
    };
}