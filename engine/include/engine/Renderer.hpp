#pragma once

#include <webgpu/webgpu_cpp.h>

#include "renderer/RenderGraph.hpp"
#include "renderer/RenderPipeline.hpp"
#include "renderer/ShaderModule.hpp"
#include "renderer/Buffer.hpp"
#include "engine/detail/ResizableTexture.hpp"
#include "engine/detail/BindGroupSet.hpp"
#include "engine/detail/DynamicBuffer.hpp"
#include "engine/PerDrawData.hpp"

namespace renderer
{

class Device;

} // namespace renderer

namespace engine
{

struct View;
struct DrawList;
struct RenderTarget;

struct RendererConfig
{
	wgpu::TextureFormat colorFormat = wgpu::TextureFormat::BGRA8Unorm;
	wgpu::TextureFormat depthFormat = wgpu::TextureFormat::Depth24Plus;
};

// Renders a single view at a time.
class Renderer
{
public:
	Renderer(renderer::Device& device, const RendererConfig& config);
	~Renderer();

	// Non-copyable.
	Renderer(const Renderer&) = delete;
	Renderer& operator=(const Renderer&) = delete;

	// Non-moveable (due to lamda capturing "this" in render graph).
	Renderer(Renderer&&) = delete;
	Renderer& operator=(Renderer&&) = delete;

	// Render a single view's draw list to the target.
	// clear:
	// - true: to clear the color/depth buffers (first view).
	// - false: to preserve previous content (additional views).
	// Multi-view support handled by calling with clear=false.
	void render(const View& view, const DrawList& drawList,
		const RenderTarget& target, bool clear = true);

private:
	void setupGraph();

	renderer::Device* device_;
	renderer::RenderGraph graph_;

	// Graph resources
	renderer::ResourceHandle backbufferHandle_;
	renderer::ResourceHandle depthHandle_;
	ResizableTexture depthTexture_;

	renderer::Buffer perViewBuffer_;
	BindGroupSet perViewGroupSet_;

	DynamicBuffer<PerDrawData> perDrawBuffer_;
	BindGroupSet perDrawGroupSet_;

	// Point cloud pipeline
	renderer::ShaderModule pointCloudShader_;
	renderer::RenderPipeline pointCloudPipeline_;
};

} // namespace engine
