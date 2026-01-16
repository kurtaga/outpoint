#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Texture.hpp"

namespace renderer
{

class Device;

// Lightweight handle to a graph-managed resource.
// Includes generation to detect stale handles after graph rebuild.
struct ResourceHandle
{
	uint32_t index = UINT32_MAX;
	uint32_t generation = 0;

	explicit operator bool() const { return index != UINT32_MAX; }
	bool operator==(const ResourceHandle& other) const = default;
};

// Color attachment configuration.
struct ColorAttachment
{
	ResourceHandle texture;
	wgpu::LoadOp loadOp = wgpu::LoadOp::Clear;
	wgpu::StoreOp storeOp = wgpu::StoreOp::Store;
	wgpu::Color clearValue = { 0.0, 0.0, 0.0, 1.0 };

	// MSAA: texture is the MSAA texture, resolveTarget is the final target.
	std::optional<ResourceHandle> resolveTarget;
};

// Depth/stencil attachment configuration.
struct DepthAttachment
{
	ResourceHandle texture;
	wgpu::LoadOp loadOp = wgpu::LoadOp::Clear;
	wgpu::StoreOp storeOp = wgpu::StoreOp::Discard;  // Often don't need to preserve depth.
	float clearValue = 1.0f;
};

// Render pass description.
struct RenderPassDesc
{
	std::string name;
	std::vector<ColorAttachment> colorAttachments;
	std::optional<DepthAttachment> depthAttachment;
};

// Context passed to render pass execute callback.
// Provides raw encoder for full control.
struct RenderPassContext
{
	wgpu::RenderPassEncoder encoder;
	uint32_t width;
	uint32_t height;
};

// Context passed to compute pass execute callback.
struct ComputePassContext
{
	wgpu::ComputePassEncoder encoder;
};

using RenderPassCallback = std::function<void(RenderPassContext&)>;

using ComputePassCallback = std::function<void(ComputePassContext&)>;

// Minimal render graph for WebGPU.
// Manages graph-owned textures and executes passes in registration order.
// Creates a single CommandEncoder per execute(), submits once at the end.
// Usage:
// RenderGraph graph(device);
// auto backbuffer = graph.importTexture("backbuffer");
// auto depth = graph.createTexture("depth", depthDesc);
// graph.addRenderPass({ "main", {{ backbuffer }}, depth }, [&](auto& ctx) {
//     ctx.encoder.SetPipeline(pipeline.handle());
//     ctx.encoder.Draw(3);
// });
//// // Frame loop:
// graph.setTexture(backbuffer, surface.acquireTextureView());
// graph.execute();
// surface.present();
//
class RenderGraph
{
public:
	RenderGraph(Device& device)
		: device_(device)
	{
	}

	~RenderGraph() = default;

	// Non-copyable.
	RenderGraph(const RenderGraph& other) = delete;
	RenderGraph& operator=(const RenderGraph& other) = delete;

	// Moveable.
	RenderGraph(RenderGraph&& other) noexcept = default;
	RenderGraph& operator=(RenderGraph&& other) noexcept = default;

	// Resource Management

	// Create graph-owned texture.
	// Created on first execute(), reused across frames.
	ResourceHandle createTexture(const std::string& name, const TextureDesc& desc);

	// Import external texture (e.g., swapchain).
	// Must call setTexture() each frame before execute().
	ResourceHandle importTexture(const std::string& name);

	// Set the view for an imported texture (call each frame).
	void setTexture(ResourceHandle handle, wgpu::TextureView view);

	// Get texture info (for creating compatible resources).
	[[nodiscard]] const TextureDesc* getTextureDesc(ResourceHandle handle) const;

	// Pass Registration

	// Add a render pass. Passes execute in registration order.
	void addRenderPass(const RenderPassDesc& desc, RenderPassCallback callback);

	// Add a compute pass.
	void addComputePass(const std::string& name, ComputePassCallback callback);

	// Clear all passes. Call if rebuilding the graph.
	void clearPasses();

	// Execution

	// Execute all passes: creates encoder, runs passes, submits.
	void execute();

private:
	// Validate handle and return index, or throw if invalid.
	uint32_t validateHandle(ResourceHandle handle) const;

	// Get texture view for a handle (imported or graph-owned).
	wgpu::TextureView getTextureView(ResourceHandle handle) const;

	// Ensure graph-owned textures are created.
	void ensureTexturesCreated();

	struct TextureSlot
	{
		std::string name;
		TextureDesc desc;
		uint32_t generation = 0;
		bool imported = false;

		// For imported: set each frame via setTexture().
		wgpu::TextureView importedView;

		// For graph-owned: created lazily, persists across frames.
		Texture ownedTexture;
	};

	struct RenderPassData
	{
		RenderPassDesc desc;
		RenderPassCallback callback;
	};

	struct ComputePassData
	{
		std::string name;
		ComputePassCallback callback;
	};

	struct PassData
	{
		enum class Type { Render, Compute };
		Type type;
		size_t index;  // Index into renderPasses_ or computePasses_.
	};

	Device& device_;

	std::vector<TextureSlot> textures_;
	std::vector<RenderPassData> renderPasses_;
	std::vector<ComputePassData> computePasses_;
	std::vector<PassData> passOrder_;  // Execution order.

	uint32_t nextGeneration_ = 1;
};

} // namespace renderer
