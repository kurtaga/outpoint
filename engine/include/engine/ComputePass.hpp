#pragma once

#include "engine/Pass.hpp"
#include "renderer/ComputePipeline.hpp"

namespace renderer
{

struct ComputePassContext;

} // namespace renderer

namespace engine
{

// Base class for compute passes.
// Owns compute pipeline.
// Derived classes implement init() and execute().
class ComputePass : public Pass
{
public:
	// Record compute commands.
	virtual void execute(renderer::ComputePassContext& context) = 0;

protected:
	ComputePass(renderer::Device& device, const RendererSharedResources& shared, std::string_view name)
		: Pass(device, shared, name)
	{
	}

	void setPipeline(renderer::ComputePipeline pipeline)
	{
		pipeline_ = std::move(pipeline);
	}

	[[nodiscard]] renderer::ComputePipeline& pipeline() { return pipeline_; }

private:
	renderer::ComputePipeline pipeline_;
};

} // namespace engine
