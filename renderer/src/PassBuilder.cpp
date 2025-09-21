//#include <renderer/PassBuilder.hpp>
//
//#include <memory>
//
//#include "renderer/Device.hpp"
//#include "renderer/Shader.hpp"
//#include "renderer/Pass.hpp"
//#include "renderer/RenderTarget.hpp"
//#include "renderer/RenderGraph.hpp"
//#include "renderer/ResourceId.hpp"
//
//namespace renderer
//{
//    PassBuilder& PassBuilder::read(std::string name, std::type_index type)
//    {
//        renderGraph_.logicalGraph().addEdge(ResourceId{ name, type }, pass_, ResourceAccess::Read);
//        return *this;
//    }
//
//    PassBuilder& PassBuilder::write(std::string name, std::type_index type)
//    {
//        renderGraph_.logicalGraph().addEdge(pass_, ResourceId{ name, type }, ResourceAccess::Write);
//        return *this;
//    }
//
//    PassBuilder::PassBuilder(RenderGraph& renderGraph)
//        : renderGraph_(renderGraph)
//    {
//    }
//
//    PassBuilder& PassBuilder::bindLayout(uint32_t group, uint32_t index,
//        wgpu::ShaderStage visibility, wgpu::BufferBindingType type, bool dynamic)
//    {
//        // Ensure enough bind group layouts exist
//        if (group >= pass_->pipelineDescriptor().bindGroupLayouts.size())
//        {
//            pass_->pipelineDescriptor().bindGroupLayouts.resize(group + 1);
//        }
//
//        // Add the binding to the appropriate group
//        pass_->pipelineDescriptor().bindGroupLayouts[group].bindings.push_back(
//            {
//                index,
//                visibility,
//                type,
//                dynamic
//            }
//        );
//
//        return *this;
//    }
//}