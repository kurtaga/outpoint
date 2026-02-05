#pragma once

#include <glm/glm.hpp>

#include "engine/RenderPass.hpp"
#include "engine/detail/DynamicBuffer.hpp"
#include "engine/detail/BindGroupSet.hpp"
#include "renderer/BindGroupLayout.hpp"

namespace engine
{

struct PerGaussianSplat
{
	glm::mat4 worldMatrix{ 1.0f };
};
static_assert(sizeof(PerGaussianSplat) % 16 == 0);

// Render pass that draws sorted gaussian splats with alpha blending.
class GaussianSplatRenderPass : public RenderPass
{
public:
	GaussianSplatRenderPass(renderer::Device& device, const RendererSharedResources& shared);

	void init(const RendererConfig& config) override;
	void execute(renderer::RenderPassContext& context) override;

private:
	renderer::BindGroupLayout dataLayout_;  // Group 1: gaussians + indices

	DynamicBuffer<PerGaussianSplat> perDrawBuffer_;
	BindGroupSet perDrawBindGroup_;  // Group 2: transform
};

} // namespace engine
