//#include "renderer/ComputePass.hpp"
//
//#include <webgpu/webgpu_cpp.h>
//
//#include "core/Utils.hpp"
//#include "renderer/Device.hpp"
//#include "renderer/Pass.hpp"
//#include "renderer/ComputePipeline.hpp"
//#include "core/FrameInput.hpp"
//
//namespace renderer
//{
//	ComputePass::ComputePass(std::string name)
//		: Pass(std::move(name))
//	{
//	}
//
//    // TODO: cache/dirty flag bind groups to boost performance
//    void ComputePass::prepare(wgpu::ComputePassEncoder passEncoder, Device& device)
//    {
//        auto& pipeline = device.pipelineCache().acquire(pipelineDescriptor());
//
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
//            std::vector<uint32_t> dynamicOffsets;
//            for (auto& entry : group)
//            {
//                entries.push_back({
//                    .binding = entry.index,
//                    .buffer = entry.buffer.handle(),
//                    .offset = 0,
//                    .size = entry.dynamic ? entry.stride : entry.buffer.size()
//                    });
//
//                if (entry.dynamic)
//                {
//                    dynamicOffsets.push_back(entry.offset);
//                }
//            }
//
//            wgpu::BindGroupDescriptor desc{};
//            desc.layout = pipeline.bindGroupLayout(groupIndex);
//            desc.entryCount = static_cast<uint32_t>(entries.size());
//            desc.entries = entries.data();
//
//            wgpu::BindGroup bindGroup = device.handle().CreateBindGroup(&desc);
//
//            // Confusing, but each dynamic element has its own offset, we get them by index then
//            // If there is no dynamic offsets then size() is 0 and data is empty,
//            // essentially the same as calling: SetBindGroup(groupIndex, bindGroup)
//            passEncoder.SetBindGroup(groupIndex, bindGroup, dynamicOffsets.size(), dynamicOffsets.data());
//        }
//    }
//
//    void ComputePass::dispatch(wgpu::ComputePassEncoder& passEncoder, uint32_t countX,
//        uint32_t countY, uint32_t countZ) const
//    {
//        Dim3 groups = {
//            core::ceil_divide(countX, workgroupSize_.x),
//            core::ceil_divide(countY, workgroupSize_.y),
//            core::ceil_divide(countZ, workgroupSize_.z)
//        };
//
//        passEncoder.DispatchWorkgroups(groups.x, groups.y, groups.z);
//    }
//
//	void ComputePass::execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry,
//        core::FrameInput& frameInput, core::FrameBuffer& frameBuffer)
//	{
//		wgpu::ComputePassDescriptor passEncoderDesc{};
//		passEncoderDesc.label = name_.c_str();
//		wgpu::ComputePassEncoder passEncoder = encoder.BeginComputePass(&passEncoderDesc);
//		
//		ComputePipeline& pipeline = device.pipelineCache().acquire(pipelineDescriptor_);
//		passEncoder.SetPipeline(pipeline.handle());
//
//		callback_(*this, passEncoder, registry, frameInput, frameBuffer);
//
//		passEncoder.End();
//	}
//}