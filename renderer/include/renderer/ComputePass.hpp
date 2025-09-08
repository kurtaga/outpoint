#pragma once

#include <string>
#include <functional>

#include "renderer/Pass.hpp"
#include "renderer/ComputePipeline.hpp"

namespace renderer
{
	struct ComputePassBindings : public PassBindings
	{
	};

	class ComputePass : public Pass
	{
	public:
		friend class ComputePassBuilder;

		using Callback = std::function<void(wgpu::ComputePassEncoder&, rrc::Registry&)>;

		ComputePass(std::string name, const ComputePipeline& pipeline);

		ComputePass(std::string name);

		void execute(Device& device, wgpu::CommandEncoder& encoder, rrc::Registry& registry) override;

		// Getters
		const ComputePipeline& pipeline() override { return pipeline_; }
		PassBindings& bindings() override { return bindings_; }

	private:
		ComputePipeline pipeline_;
		Callback callback_;
		ComputePassBindings bindings_;
	};
}