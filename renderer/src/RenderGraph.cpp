#include "renderer/RenderGraph.hpp"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <iostream>

#include "renderer/Device.hpp"

namespace renderer
{

ResourceHandle RenderGraph::createTexture(const GraphTextureDesc& desc)
{
	uint32_t index = static_cast<uint32_t>(textures_.size());
	uint32_t generation = nextGeneration_++;

	textures_.push_back({
		.name = desc.label,
		.generation = generation,
		.version = 0,
		.imported = false,
		.importedView = nullptr,
		.desc = desc,
		.ownedTexture = {}  // Created/resized in ensureTextureSize().
	});

	std::cout << "RenderGraph: registered texture '" << desc.label << "' [" << index << "]" << std::endl;

	return { index, generation };
}

ResourceHandle RenderGraph::importTexture(const std::string& name)
{
	uint32_t index = static_cast<uint32_t>(textures_.size());
	uint32_t generation = nextGeneration_++;

	textures_.push_back({
		.name = name,
		.generation = generation,
		.version = 0,
		.imported = true,
		.importedView = nullptr,
		.desc = {},
		.ownedTexture = {}
	});

	std::cout << "RenderGraph: imported texture '" << name << "' [" << index << "]" << std::endl;

	return { index, generation };
}

void RenderGraph::setTexture(ResourceHandle handle, wgpu::TextureView view)
{
	uint32_t index = validateHandle(handle);
	auto& slot = textures_[index];

	if (!slot.imported)
	{
		throw std::runtime_error("RenderGraph: setTexture() called on non-imported texture '"
			+ slot.name + "'");
	}

	slot.importedView = view;
}

const TextureDesc* RenderGraph::getTextureDesc(ResourceHandle handle) const
{
	uint32_t index = validateHandle(handle);
	const auto& slot = textures_[index];

	if (slot.imported || !slot.ownedTexture)
	{
		return nullptr;  // Imported textures or not-yet-created textures have no desc.
	}

	// The Texture class stores dimensions but not a TextureDesc struct.
	// Prefer using getTextureVersion() for cache invalidation.
	return nullptr;
}

uint32_t RenderGraph::getTextureVersion(ResourceHandle handle) const
{
	uint32_t index = validateHandle(handle);
	return textures_[index].version;
}

void RenderGraph::addRenderPass(const RenderPassDesc& desc, RenderPassCallback callback)
{
	size_t index = renderPasses_.size();
	renderPasses_.push_back({ desc, std::move(callback) });
	passOrder_.push_back({ PassData::Type::Render, index });

	std::cout << "RenderGraph: added render pass '" << desc.name << "'" << std::endl;
}

void RenderGraph::addComputePass(const std::string& name, ComputePassCallback callback)
{
	size_t index = computePasses_.size();
	computePasses_.push_back({ name, std::move(callback) });
	passOrder_.push_back({ PassData::Type::Compute, index });

	std::cout << "RenderGraph: added compute pass '" << name << "'" << std::endl;
}

void RenderGraph::clearPasses()
{
	renderPasses_.clear();
	computePasses_.clear();
	passOrder_.clear();
}

void RenderGraph::executeImpl(const void* frameData, const std::type_info* frameType,
                              const ExecuteOptions& options)
{
	// Validate frame dimensions if needed for MatchFrame/ScaleFrame textures.
	for (const auto& slot : textures_)
	{
		if (!slot.imported && slot.desc.sizeMode != SizeMode::Absolute)
		{
			if (options.frameWidth == 0 || options.frameHeight == 0)
			{
				throw std::runtime_error(
					"RenderGraph: frameWidth/frameHeight required for texture '" + slot.name + "'");
			}
			break;
		}
	}

	// Ensure textures are created/resized to correct dimensions.
	for (auto& slot : textures_)
	{
		ensureTextureSize(slot, options.frameWidth, options.frameHeight);
	}

	// Create single command encoder for the whole frame.
	auto encoder = device_.createCommandEncoder("RenderGraph");

	// Execute passes in registration order.
	for (const auto& pass : passOrder_)
	{
		if (pass.type == PassData::Type::Render)
		{
			const auto& passData = renderPasses_[pass.index];
			const auto& desc = passData.desc;

			// Build color attachments.
			std::vector<wgpu::RenderPassColorAttachment> colorAttachments;
			colorAttachments.reserve(desc.colorAttachments.size());

			uint32_t width = 0;
			uint32_t height = 0;

			for (const auto& attachment : desc.colorAttachments)
			{
				wgpu::TextureView view = getTextureView(attachment.texture);

				wgpu::RenderPassColorAttachment wgpuAttachment{};
				wgpuAttachment.view = view;
				// Apply override if set, otherwise use the pass's configured load op.
				wgpuAttachment.loadOp = options.colorLoadOverride.value_or(attachment.loadOp);
				wgpuAttachment.storeOp = attachment.storeOp;
				wgpuAttachment.clearValue = attachment.clearValue;

				// MSAA resolve target.
				if (attachment.resolveTarget)
				{
					wgpuAttachment.resolveTarget = getTextureView(*attachment.resolveTarget);
				}

				colorAttachments.push_back(wgpuAttachment);

				// Get dimensions from first attachment's texture.
				if (width == 0)
				{
					uint32_t index = validateHandle(attachment.texture);
					const auto& slot = textures_[index];
					if (!slot.imported && slot.ownedTexture)
					{
						width = slot.ownedTexture.width();
						height = slot.ownedTexture.height();
					}
				}
			}

			// Build depth attachment.
			std::optional<wgpu::RenderPassDepthStencilAttachment> depthAttachment;
			if (desc.depthAttachment)
			{
				const auto& da = *desc.depthAttachment;
				wgpu::RenderPassDepthStencilAttachment wgpuDepth{};
				wgpuDepth.view = getTextureView(da.texture);
				// Apply override if set, otherwise use the pass's configured load op.
				wgpuDepth.depthLoadOp = options.depthLoadOverride.value_or(da.loadOp);
				wgpuDepth.depthStoreOp = da.storeOp;
				wgpuDepth.depthClearValue = da.clearValue;
				wgpuDepth.depthReadOnly = false;
				// Stencil not used.
				wgpuDepth.stencilLoadOp = wgpu::LoadOp::Undefined;
				wgpuDepth.stencilStoreOp = wgpu::StoreOp::Undefined;

				depthAttachment = wgpuDepth;

				// Get dimensions from depth if not set.
				if (width == 0)
				{
					uint32_t index = validateHandle(da.texture);
					const auto& slot = textures_[index];
					if (!slot.imported && slot.ownedTexture)
					{
						width = slot.ownedTexture.width();
						height = slot.ownedTexture.height();
					}
				}
			}

			// Fall back to frame dimensions if we couldn't get texture dimensions.
			if (width == 0)
			{
				width = options.frameWidth;
				height = options.frameHeight;
			}

			// Begin render pass.
			wgpu::RenderPassDescriptor passDesc{};
			passDesc.label = desc.name.c_str();
			passDesc.colorAttachmentCount = colorAttachments.size();
			passDesc.colorAttachments = colorAttachments.data();
			passDesc.depthStencilAttachment = depthAttachment ? &*depthAttachment : nullptr;

			wgpu::RenderPassEncoder passEncoder = encoder.BeginRenderPass(&passDesc);

			// Auto-set viewport and scissor if provided.
			if (options.viewport)
			{
				const auto& vp = *options.viewport;
				passEncoder.SetViewport(vp.x, vp.y, vp.width, vp.height, 0.0f, 1.0f);
				passEncoder.SetScissorRect(
					static_cast<uint32_t>(vp.x),
					static_cast<uint32_t>(vp.y),
					static_cast<uint32_t>(vp.width),
					static_cast<uint32_t>(vp.height)
				);
			}

			// Build context with frame data.
			RenderPassContext ctx;
			ctx.graph_ = this;
			ctx.encoder = passEncoder;
			ctx.width = width;
			ctx.height = height;
			ctx.frameData_ = frameData;
			ctx.frameType_ = frameType;

			passData.callback(ctx);

			// End pass.
			passEncoder.End();
		}
		else // Compute
		{
			const auto& passData = computePasses_[pass.index];

			wgpu::ComputePassDescriptor passDesc{};
			passDesc.label = passData.name.c_str();

			wgpu::ComputePassEncoder passEncoder = encoder.BeginComputePass(&passDesc);

			// Build context with frame data.
			ComputePassContext ctx;
			ctx.encoder = passEncoder;
			ctx.frameData_ = frameData;
			ctx.frameType_ = frameType;

			passData.callback(ctx);

			passEncoder.End();
		}
	}

	// Finish and submit.
	wgpu::CommandBuffer commands = encoder.Finish();
	device_.submit({ &commands, 1 });
}

uint32_t RenderGraph::validateHandle(ResourceHandle handle) const
{
	if (handle.index >= textures_.size())
	{
		throw std::runtime_error("RenderGraph: invalid resource handle (index out of range)");
	}

	const auto& slot = textures_[handle.index];
	if (slot.generation != handle.generation)
	{
		throw std::runtime_error("RenderGraph: stale resource handle for '" + slot.name
			+ "' (generation mismatch)");
	}

	return handle.index;
}

wgpu::TextureView RenderGraph::getTextureView(ResourceHandle handle) const
{
	uint32_t index = validateHandle(handle);
	const auto& slot = textures_[index];

	if (slot.imported)
	{
		if (!slot.importedView)
		{
			throw std::runtime_error("RenderGraph: imported texture '" + slot.name
				+ "' not set (call setTexture() before execute())");
		}
		return slot.importedView;
	}
	else
	{
		if (!slot.ownedTexture)
		{
			throw std::runtime_error("RenderGraph: graph-owned texture '" + slot.name
				+ "' not created");
		}
		return slot.ownedTexture.createView();
	}
}

void RenderGraph::ensureTextureSize(TextureSlot& slot, uint32_t frameWidth, uint32_t frameHeight)
{
	if (slot.imported)
	{
		return;
	}

	const auto& desc = slot.desc;

	// Calculate target dimensions based on SizeMode.
	uint32_t targetWidth, targetHeight;
	switch (desc.sizeMode)
	{
		case SizeMode::MatchFrame:
			targetWidth = frameWidth;
			targetHeight = frameHeight;
			break;
		case SizeMode::ScaleFrame:
			targetWidth = std::max(1u, static_cast<uint32_t>(std::ceil(frameWidth * desc.scale)));
			targetHeight = std::max(1u, static_cast<uint32_t>(std::ceil(frameHeight * desc.scale)));
			break;
		case SizeMode::Absolute:
			targetWidth = desc.width;
			targetHeight = desc.height;
			break;
		default:
			targetWidth = frameWidth;
			targetHeight = frameHeight;
			break;
	}

	// Skip if size unchanged and texture exists.
	if (slot.ownedTexture &&
		slot.ownedTexture.width() == targetWidth &&
		slot.ownedTexture.height() == targetHeight)
	{
		return;
	}

	// Create/recreate texture with new size.
	TextureDesc gpuDesc{
		.width = targetWidth,
		.height = targetHeight,
		.format = desc.format,
		.usage = desc.usage,
		.label = desc.label,
	};
	slot.ownedTexture = device_.createTexture(gpuDesc);
	slot.version++;  // Increment version for cache invalidation.

	std::cout << "RenderGraph: created/resized texture '" << slot.name
		<< "' " << targetWidth << "x" << targetHeight << " (version " << slot.version << ")" << std::endl;
}

wgpu::TextureView RenderPassContext::textureView(ResourceHandle handle) const
{
	return graph_->getTextureView(handle);
}

uint32_t RenderPassContext::textureVersion(ResourceHandle handle) const
{
	uint32_t index = graph_->validateHandle(handle);
	return graph_->textures_[index].version;
}

} // namespace renderer
