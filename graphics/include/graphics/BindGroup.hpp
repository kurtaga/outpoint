#pragma once

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "graphics/Descriptors.hpp"
#include "graphics/Device.hpp"
#include "graphics/PipelineCache.hpp"
#include "graphics/Resource.hpp"

namespace graphics
{

struct BindGroupEntry
{
	wgpu::BindGroupEntry entry;
	ResourceId id;

	// Buffer ctor.
	BindGroupEntry(std::uint32_t binding, const Resource<wgpu::Buffer>& buffer,
		std::uint64_t offset = 0, std::uint64_t size = wgpu::kWholeSize)
		: entry{
			  .binding = binding,
			  .buffer = buffer,
			  .offset = offset,
			  .size = size,
		  },
		  id{buffer.id()}
	{
	}

	// Sampler ctor.
	BindGroupEntry(
		std::uint32_t binding, const Resource<wgpu::Sampler>& sampler)
		: entry{
			  .binding = binding,
			  .sampler = sampler,
		  },
		  id{sampler.id()}
	{
	}

	// Texture view ctor.
	BindGroupEntry(
		std::uint32_t binding, const Resource<wgpu::TextureView>& textureView)
		: entry{
			  .binding = binding,
			  .textureView = textureView,
		  },
		  id{textureView.id()}
	{
	}

	bool operator==(const BindGroupEntry& other) const
	{
		return entry.binding == other.entry.binding && id == other.id &&
			entry.offset == other.entry.offset &&
			entry.size == other.entry.size;
	}
};

class BindGroup
{
public:
	// (Re)build only if bind group entries have changed.
	bool build(const Device& device, PipelineCache& pipelineCache,
		const BindGroupLayoutDescriptor& layout,
		std::initializer_list<BindGroupEntry> entries)
	{
		if (bindGroup_ && std::ranges::equal(entries, entries_))
		{
			return false;
		}

		std::vector<wgpu::BindGroupEntry> wgpuEntries;
		wgpuEntries.reserve(entries.size());
		for (const BindGroupEntry& entry : entries)
		{
			wgpuEntries.push_back(entry.entry);
		}

		entries_.assign(entries.begin(), entries.end());
		bindGroup_ = device.createBindGroup(BindGroupDescriptor{
			.label = layout.label,
			.layout = *pipelineCache.load(layout),
			.entries = wgpuEntries,
		});

		return true;
	}

	operator const wgpu::BindGroup&() const { return bindGroup_; }

private:
	std::vector<BindGroupEntry> entries_;
	wgpu::BindGroup bindGroup_;
};

} // namespace graphics
