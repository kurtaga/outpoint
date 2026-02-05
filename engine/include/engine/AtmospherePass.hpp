#pragma once

#include "engine/RenderPass.hpp"
#include "renderer/BindGroupLayout.hpp"
#include "renderer/BindGroup.hpp"
#include "renderer/RenderGraph.hpp"

namespace engine
{

class AtmospherePass : public RenderPass
{
public:
	AtmospherePass(renderer::Device& device, const RendererSharedResources& shared);

	void init(const RendererConfig& config) override;
	void execute(renderer::RenderPassContext& context) override;

	// Set graph resource handles after graph setup.
	void setTextureHandles(
		renderer::ResourceHandle depthHandle,
		renderer::ResourceHandle colorHandle);

private:
	renderer::BindGroupLayout bindGroupLayout_;

	renderer::ResourceHandle depthHandle_;
	renderer::ResourceHandle colorHandle_;
};

} // namespace engine
