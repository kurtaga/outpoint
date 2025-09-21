//#include "renderer/Pass.hpp"
//
//#include <string>
//#include <vector>
//#include <functional>
//#include <variant>
//
//#include <webgpu/webgpu_cpp.h>
//
//#include "rrc/Registry.hpp"
//#include "rc/r/BufferGpu.hpp"
//#include "renderer/Device.hpp"
//#include "renderer/Pipeline.hpp"
//
//namespace renderer
//{
//	Pass::Pass(std::string name)
//		: name_(std::move(name))
//	{
//	}
//
//    /*void Pass::prepare(Device& device, wgpu::ComputePassEncoder passEncoder)
//    {
//        size_t groupSize = bindings_.size();
//        for (size_t groupIndex = 0; groupIndex < groupSize; groupIndex++)
//        {
//            auto& group = bindings_[groupIndex];
//            if (group.empty())
//            {
//                continue;
//            }
//
//            std::vector<wgpu::BindGroupEntry> entries;
//            for (auto& entry : group)
//            {
//                entries.push_back({
//                    .binding = entry.index,
//                    .buffer = entry.buffer.handle(),
//                    .offset = 0,
//                    .size = entry.buffer.size()
//                    });
//            }
//
//            auto& pipeline = device.pipelineCache().acquirePolymorphic(pipelineDescriptor());
//
//            wgpu::BindGroupDescriptor desc{};
//            desc.layout = pipeline.bindGroupLayout(groupIndex);
//            desc.entryCount = static_cast<uint32_t>(entries.size());
//            desc.entries = entries.data();
//
//            wgpu::BindGroup bindGroup = device.handle().CreateBindGroup(&desc);
//            
//            passEncoder.SetBindGroup(groupIndex, bindGroup);
//        }
//    }*/
//}
