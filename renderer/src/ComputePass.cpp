#include "renderer/ComputePass.hpp"

#include <webgpu/webgpu_cpp.h>

#include "renderer/Pass.hpp"
#include "renderer/ComputePipeline.hpp"

namespace renderer
{
	ComputePass::ComputePass(std::string name, const ComputePipeline& pipeline)
		: Pass(std::move(name)), pipeline_(pipeline)
	{
	}

	ComputePass::ComputePass(std::string name)
		: Pass(std::move(name))
	{
	}

	void ComputePass::execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry)
	{
		// Begin compute pass
		wgpu::ComputePassDescriptor passDesc{};
		wgpu::ComputePassEncoder passEncoder = encoder.BeginComputePass(&passDesc);

		passEncoder.SetPipeline(pipeline_.handle());

		// Automatic binding of resources
		{
			// Bind groups
			std::vector<wgpu::BindGroup> bindGroups = createBindGroups(device, registry);
			for (uint32_t groupIndex = 0; groupIndex < bindGroups.size(); groupIndex++)
			{
				if (bindGroups[groupIndex]) // skip empty
				{
					passEncoder.SetBindGroup(groupIndex, bindGroups[groupIndex]);
				}
			}
		}

		callback_(passEncoder, registry, *this);

		passEncoder.End();
	}

	void ComputePass::build(Device& device)
	{
		pipeline_ = ComputePipeline(pipelineDescriptor_, device);
	}
}