#pragma once

#include <glm/glm.hpp>

#include "engine/RenderPass.hpp"
#include "engine/detail/DynamicBuffer.hpp"
#include "renderer/BindGroupLayout.hpp"
#include "renderer/BindGroup.hpp"

namespace engine
{

struct PerPointCloud
{
	glm::mat4 worldMatrix{ 1.0f };
	float pointSpacingMeters = 1.0f;
	float _pad0[3] = { 0.0f };
};
static_assert(sizeof(PerPointCloud) % 16 == 0);

class PointCloudRenderPass : public RenderPass
{
public:
	PointCloudRenderPass(renderer::Device& device, const RendererSharedResources& shared);

	void init(const RendererConfig& config) override;
	void execute(renderer::RenderPassContext& context) override;

private:
	renderer::BindGroupLayout perDrawLayout_;
	DynamicBuffer<PerPointCloud> perDrawBuffer_;
	renderer::BindGroup perDrawGroup_;
};

} // namespace engine
