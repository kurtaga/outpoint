#pragma once

#include <utility>

#include "renderer/RenderGraph.hpp"

namespace engine
{

class Engine;

constexpr wgpu::TextureFormat INTERMEDIATE_FORMAT =
	wgpu::TextureFormat::RGBA16Float;

struct RenderGraphFinalTarget
{
	renderer::RenderGraphResource resource;
};

struct RenderGraphIntermediateTarget
{
	renderer::RenderGraphResource resources[2];
	uint32_t current = 0;

	renderer::RenderGraphResource write(renderer::RenderGraphBuilder& builder);

	std::pair<renderer::RenderGraphResource, renderer::RenderGraphResource>
		readWrite(renderer::RenderGraphBuilder& builder);

	renderer::RenderGraphResource read(renderer::RenderGraphBuilder& builder);
};

struct RenderGraphDepthTarget
{
	renderer::RenderGraphResource resource;

	renderer::RenderGraphResource write(renderer::RenderGraphBuilder& builder);

	renderer::RenderGraphResource read(renderer::RenderGraphBuilder& builder);
};

struct RenderGraphTargetsPlugin
{
	void require(Engine& engine);

	void build(Engine& engine);

	void finish(Engine& engine);
};

} // namespace engine
