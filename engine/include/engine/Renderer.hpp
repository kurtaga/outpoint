#pragma once

#include <webgpu/webgpu_cpp.h>

#include "renderer/RenderGraph.hpp"
#include "renderer/RenderPipeline.hpp"
#include "renderer/ShaderModule.hpp"
#include "renderer/Buffer.hpp"
#include "engine/ResizableTexture.hpp"
#include "engine/BindGroupSet.hpp"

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
// Multi-view support is handled by calling render() multiple times with clear=false.
class Renderer
{
public:
	Renderer(renderer::Device& device, const RendererConfig& config);
	~Renderer();

	// Non-copyable.
	Renderer(const Renderer&) = delete;
	Renderer& operator=(const Renderer&) = delete;

	// Non-moveable (due to lamda capturing 'this' in render graph).
	Renderer(Renderer&&) = delete;
	Renderer& operator=(Renderer&&) = delete;

	// Render a single view's draw list to the target.
	// clear:
	// - true: to clear the color/depth buffers (first view).
	// - false: to preserve previous content (additional views).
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

	renderer::Buffer perFrameBuffer_;
	BindGroupSet perFrameGroupSet_;

	renderer::Buffer perDrawBuffer_;
	BindGroupSet perDrawGroupSet_;

	// Point cloud pipeline
	renderer::ShaderModule pointCloudShader_;
	renderer::RenderPipeline pointCloudPipeline_;
	renderer::Buffer quadVertexBuffer_;  // Shared quad for billboard instancing
};

} // namespace engine
