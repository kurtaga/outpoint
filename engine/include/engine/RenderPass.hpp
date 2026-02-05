#pragma once

#include "engine/Pass.hpp"
#include "renderer/RenderPipeline.hpp"

namespace renderer
{

struct RenderPassContext;

} // namespace renderer

namespace engine
{

// Base class for render passes.
// Owns render pipeline.
// Derived classes implement init() and execute().
class RenderPass : public Pass
{
public:
	// Record draw commands.
	virtual void execute(renderer::RenderPassContext& context) = 0;

protected:
	RenderPass(renderer::Device& device, const RendererSharedResources& shared, std::string_view name)
		: Pass(device, shared, name)
	{
	}

	void setPipeline(renderer::RenderPipeline pipeline)
	{
		pipeline_ = std::move(pipeline);
	}

	[[nodiscard]] renderer::RenderPipeline& pipeline() { return pipeline_; }

private:
	renderer::RenderPipeline pipeline_;
};

} // namespace engine
