#pragma once

#include "engine/ComputePass.hpp"
#include "renderer/BindGroupLayout.hpp"
#include "renderer/Buffer.hpp"

namespace engine
{

// Compute pass that performs bitonic sort on gaussian splats by depth.
// Sorts back-to-front for correct alpha blending.
class GaussianSplatSortPass : public ComputePass
{
public:
	GaussianSplatSortPass(renderer::Device& device, const RendererSharedResources& shared);

	void init(const RendererConfig& config) override;
	void execute(renderer::ComputePassContext& context) override;

private:
	renderer::BindGroupLayout dataLayout_;    // Group 0: depths + indices
	renderer::BindGroupLayout paramsLayout_;  // Group 1: sort params
	renderer::Buffer paramsBuffer_;
};

} // namespace engine
