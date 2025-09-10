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

    // TODO: pass builder currently is tied to render graph, it would be very useful
    // if there was some more general builder and then there would be a specific 
    // thing to build specifically passes for render graph?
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
            wgpu::ShaderStage visibility, wgpu::BufferBindingType type, bool dynamic = false);

    protected:
        PassBuilder(RenderGraph& renderGraph);

        virtual ~PassBuilder() = default; // keep polymorphic

        RenderGraph& renderGraph_;
        Pass* pass_ = nullptr;
    };
}