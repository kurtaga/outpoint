#pragma once

#include <cassert>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <typeinfo>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "renderer/Texture.hpp"

namespace renderer
{

class Device;
class RenderGraph;

// Size mode for render graph-managed textures.
enum class SizeMode
{
	MatchFrame, // uses frame dimensions (passed to execute())
	ScaleFrame, // uses frame dimensions * scale
	Absolute, // fixed dimensions
};

// Descriptor for graph-managed textures.
// Named RenderGraphTextureDesc to distinguish from renderer::TextureDesc.
struct GraphTextureDesc
{
	wgpu::TextureFormat format = wgpu::TextureFormat::RGBA8Unorm;
	TextureUsage usage = TextureUsage::RenderTarget;
	SizeMode sizeMode = SizeMode::MatchFrame;

	float scale = 1.0f; // for ScaleFrame mode

	uint32_t width = 0; // for Absolute mode
	uint32_t height = 0; // for Absolute mode

	std::string label;
};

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
	// It's often we don't need to preserve depth.
	wgpu::StoreOp storeOp = wgpu::StoreOp::Discard;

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
// Provides raw encoder and type-safe access to frame data.
struct RenderPassContext
{
	wgpu::RenderPassEncoder encoder;
	uint32_t width = 0;
	uint32_t height = 0;

	// Type-safe access to frame data passed to execute().
	// Asserts if no frame data was provided or type doesn't match.
	template<typename T>
	const T& frame() const
	{
		assert(frameData_ && "No frame data provided to execute()");
		assert(frameType_ && *frameType_ == typeid(T) && "Frame data type mismatch");

		return *static_cast<const T*>(frameData_);
	}

	// Check if frame data is available.
	bool hasFrameData() const
	{
		return frameData_ != nullptr;
	}

	// Access texture view within pass execution.
	[[nodiscard]] wgpu::TextureView textureView(ResourceHandle handle) const;

	// Get texture version for cache invalidation.
	// Version increments whenever the texture is recreated (e.g., on resize).
	[[nodiscard]] uint32_t textureVersion(ResourceHandle handle) const;

private:
	friend class RenderGraph;

	RenderGraph* graph_ = nullptr;
	const void* frameData_ = nullptr;
	const std::type_info* frameType_ = nullptr;
};

// Context passed to compute pass execute callback.
struct ComputePassContext
{
	wgpu::ComputePassEncoder encoder;

	template<typename T>
	const T& frame() const
	{
		assert(frameData_ && "No frame data provided to execute()");
		assert(frameType_ && *frameType_ == typeid(T) && "Frame data type mismatch");

		return *static_cast<const T*>(frameData_);
	}

	bool hasFrameData() const
	{
		return frameData_ != nullptr;
	}

private:
	friend class RenderGraph;

	const void* frameData_ = nullptr;
	const std::type_info* frameType_ = nullptr;
};

using RenderPassCallback = std::function<void(RenderPassContext&)>;

using ComputePassCallback = std::function<void(ComputePassContext&)>;

// Viewport rectangle for auto-setting viewport/scissor in render passes.
struct Viewport
{
	float x = 0.0f;
	float y = 0.0f;
	float width = 0.0f;
	float height = 0.0f;
};

// Options for RenderGraph::execute().
struct ExecuteOptions
{
	// Frame dimensions for MatchFrame/ScaleFrame textures.
	// Required when using textures with non-Absolute SizeMode.
	uint32_t frameWidth = 0;
	uint32_t frameHeight = 0;

	// If set, overrides the loadOp for all color attachments.
	std::optional<wgpu::LoadOp> colorLoadOverride;

	// If set, overrides the loadOp for the depth attachment.
	std::optional<wgpu::LoadOp> depthLoadOverride;

	// If set, auto-applies viewport and scissor to all render passes.
	std::optional<Viewport> viewport;
};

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
// // Frame loop:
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

	// Create graph-owned transient texture.
	// Textures are created/resized automatically in execute() based on SizeMode.
	ResourceHandle createTexture(const GraphTextureDesc& desc);

	// Import external texture (e.g., swapchain).
	// Must call setTexture() each frame before execute().
	ResourceHandle importTexture(const std::string& name);

	// Set the view for an imported texture (call each frame).
	void setTexture(ResourceHandle handle, wgpu::TextureView view);

	// Get texture info (for creating compatible resources).
	// Returns nullptr for imported textures or if texture not yet created.
	// Note: Prefer using textureVersion() for cache invalidation.
	[[nodiscard]] const TextureDesc* getTextureDesc(ResourceHandle handle) const;

	// Get texture version for cache invalidation (increments on resize).
	[[nodiscard]] uint32_t getTextureVersion(ResourceHandle handle) const;

	// Pass Registration

	// Add a render pass. Passes execute in registration order.
	void addRenderPass(const RenderPassDesc& desc, RenderPassCallback callback);

	// Add a compute pass.
	void addComputePass(const std::string& name, ComputePassCallback callback);

	// Clear all passes. Call if rebuilding the graph.
	void clearPasses();

	// Execution

	// Execute all passes with typed frame data.
	// Frame data is accessible in pass callbacks via ctx.frame<T>().
	template<typename T>
	void execute(const T& frameData, const ExecuteOptions& options = {})
	{
		executeImpl(&frameData, &typeid(T), options);
	}

	// Execute all passes without frame data.
	// Passes calling ctx.frame<T>() will assert.
	void execute(const ExecuteOptions& options = {})
	{
		executeImpl(nullptr, nullptr, options);
	}

private:
	friend struct RenderPassContext;

	struct TextureSlot
	{
		std::string name;
		uint32_t generation = 0;  // Handle generation (for stale detection)
		uint32_t version = 0;     // Increments on resize (for cache invalidation)
		bool imported = false;

		// For imported textures: set each frame via setTexture().
		wgpu::TextureView importedView;

		// For owned textures:
		GraphTextureDesc desc;    // The description (with SizeMode)
		Texture ownedTexture;     // Actual GPU texture
	};

	// Internal execute implementation.
	void executeImpl(const void* frameData, const std::type_info* frameType,
	                 const ExecuteOptions& options);

	// Validate handle and return index, or throw if invalid.
	uint32_t validateHandle(ResourceHandle handle) const;

	// Get texture view for a handle (imported or graph-owned).
	wgpu::TextureView getTextureView(ResourceHandle handle) const;

	// Ensure transient texture has correct size, recreating if needed.
	void ensureTextureSize(TextureSlot& slot, uint32_t frameWidth, uint32_t frameHeight);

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
