#pragma once

#include "engine/ComputePass.hpp"
#include "renderer/BindGroupLayout.hpp"

namespace engine
{

// Compute pass that calculates depth for each gaussian splat.
// Used for back-to-front sorting for alpha blending.
class GaussianSplatPreprocessPass : public ComputePass
{
public:
	GaussianSplatPreprocessPass(renderer::Device& device, const RendererSharedResources& shared);

	void init(const RendererConfig& config) override;
	void execute(renderer::ComputePassContext& context) override;

private:
	renderer::BindGroupLayout dataLayout_;   // Group 1: gaussians + transform
	renderer::BindGroupLayout depthLayout_;  // Group 2: depths (output)
};

} // namespace engine
