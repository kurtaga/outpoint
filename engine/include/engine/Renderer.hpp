#pragma once

#include <memory>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "renderer/RenderGraph.hpp"
#include "renderer/Buffer.hpp"
#include "renderer/Sampler.hpp"
#include "renderer/BindGroupLayout.hpp"
#include "renderer/BindGroup.hpp"

namespace renderer
{

class Device;

} // namespace renderer

namespace engine
{

struct View;
struct DrawList;
struct RenderTarget;
class Pass;

struct RendererConfig
{
	wgpu::TextureFormat colorFormat = wgpu::TextureFormat::BGRA8Unorm;
	wgpu::TextureFormat depthFormat = wgpu::TextureFormat::Depth24Plus;
};

struct RendererSharedResources
{
	renderer::Buffer perViewBuffer;
	renderer::BindGroupLayout perViewBindGroupLayout;
	renderer::BindGroup perViewBindGroup;

	renderer::Sampler linearSampler;
	renderer::Sampler nearestSampler;
};

// Per-frame data passed to render passes.
struct FrameData
{
	const DrawList& draws;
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
	template <typename T, typename... Args>
	T* addPass(Args&&... args);

	renderer::Device& device_;

	renderer::RenderGraph graph_;

	RendererConfig config_;

	RendererSharedResources sharedResources_;

	// Graph resources
	renderer::ResourceHandle backbufferHandle_;
	renderer::ResourceHandle intermediateHandle_;
	renderer::ResourceHandle depthHandle_;

	// Passes
	std::vector<std::unique_ptr<Pass>> passes_;
};

} // namespace engine
