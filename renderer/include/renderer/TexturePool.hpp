#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "core/Hash.hpp"
#include "renderer/Device.hpp"
#include "renderer/Texture.hpp"

namespace renderer
{

// Recycling pool for transient render-graph textures. Object pooling — whole
// textures reused by descriptor — because WebGPU exposes no memory aliasing /
// placed resources. Driven through RenderGraphTexture::create/destroy (the
// allocator seam): create() -> acquire, destroy() -> release, plus tick() once
// per frame to age and evict idle textures. Mirrors Bevy's TextureCache.
class TexturePool
{
public:
	// Reuse a free texture matching desc, else create one. Returns the default
	// view; the pool owns the texture and keeps it alive across frames.
	wgpu::TextureView acquire(Device& device, const TextureDesc& desc)
	{
		std::vector<Entry>& bucket = textures_[desc];

		for (Entry& entry : bucket)
		{
			if (!entry.taken)
			{
				entry.taken = true;
				entry.framesSinceLastUse = 0;
				return entry.view;
			}
		}

		Texture texture = device.createTexture(desc);
		wgpu::TextureView view = texture.createView();

		bucket.push_back(Entry{
			.texture = std::move(texture),
			.view = view,
			.taken = true,
			.framesSinceLastUse = 0 });

		return view;
	}

	// Return a texture to the pool, free for reuse.
	void release(const TextureDesc& desc, const wgpu::TextureView& view)
	{
		auto it = textures_.find(desc);
		if (it == textures_.end())
		{
			return;
		}

		for (Entry& entry : it->second)
		{
			if (entry.view.Get() == view.Get())
			{
				entry.taken = false;
				return;
			}
		}
	}

	// Once per frame: age idle textures, evict those unused for a few frames.
	void tick()
	{
		for (auto& [desc, bucket] : textures_)
		{
			for (Entry& entry : bucket)
			{
				if (!entry.taken)
				{
					entry.framesSinceLastUse++;
				}
			}

			std::erase_if(bucket, [](const Entry& entry)
				{
					return !entry.taken
						&& entry.framesSinceLastUse >= EVICTION_DELAY;
				});
		}
	}

private:
	static constexpr uint32_t EVICTION_DELAY = 3;

	struct Entry
	{
		Texture texture;
		wgpu::TextureView view;
		bool taken = false;
		uint32_t framesSinceLastUse = 0;
	};

	// Descriptor identity, label excluded (debug-only, must not split buckets).
	struct DescHash
	{
		std::size_t operator()(const TextureDesc& desc) const
		{
			std::size_t seed = 0;
			core::hash::field(seed, desc.width);
			core::hash::field(seed, desc.height);
			core::hash::field(seed, desc.depthOrArrayLayers);
			core::hash::field(seed, desc.dimension);
			core::hash::field(seed, desc.format);
			core::hash::field(seed, desc.usage);
			core::hash::field(seed, desc.mipLevelCount);
			core::hash::field(seed, desc.sampleCount);
			return seed;
		}
	};

	struct DescEqual
	{
		bool operator()(const TextureDesc& a, const TextureDesc& b) const
		{
			return a.width == b.width
				&& a.height == b.height
				&& a.depthOrArrayLayers == b.depthOrArrayLayers
				&& a.dimension == b.dimension
				&& a.format == b.format
				&& a.usage == b.usage
				&& a.mipLevelCount == b.mipLevelCount
				&& a.sampleCount == b.sampleCount;
		}
	};

	std::unordered_map<TextureDesc, std::vector<Entry>, DescHash, DescEqual>
		textures_;
};

} // namespace renderer
