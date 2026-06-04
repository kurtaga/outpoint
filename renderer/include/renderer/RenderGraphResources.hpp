#pragma once

#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "renderer/RenderGraphTexture.hpp"

namespace renderer
{

using RenderGraphResource = uint32_t;

struct RenderGraphResourceNode
{
	uint32_t entryIndex = 0;
	uint32_t version = 0;
	int32_t producer = -1;
	uint32_t readerCount = 0;
};

enum class RenderGraphResourceType : uint8_t
{
	Transient,
	Imported
};

using RenderGraphResourceData = std::variant<RenderGraphTexture>;

struct RenderGraphResourceEntry
{
	std::string label;
	RenderGraphResourceType type = RenderGraphResourceType::Transient;
	uint32_t nextVersion = 1;
	RenderGraphResourceData data;
};

class RenderGraphResources
{
public:
	template<typename T>
	RenderGraphResource import(T data, std::string_view label = "")
	{
		uint32_t entryIndex = addEntry(label,
			RenderGraphResourceType::Imported,
			RenderGraphResourceData{ std::move(data )});

		return addNode(entryIndex, 0);
	}

	template<typename T>
	RenderGraphResource create(T data, std::string_view label = "")
	{
		uint32_t entryIndex = addEntry(label,
			RenderGraphResourceType::Transient,
			RenderGraphResourceData{ std::move(data )});

		return addNode(entryIndex, 0);
	}

	RenderGraphResource bump(RenderGraphResource handle)
	{
		uint32_t nextVersion = entry(handle).nextVersion++; // also increment
		uint32_t entryIndex = node(handle).entryIndex;

		return addNode(entryIndex, nextVersion);
	}

	// Accessors.
	RenderGraphResourceNode& node(RenderGraphResource handle)
	{
		return nodes_[handle];
	}

	RenderGraphResourceEntry& entry(RenderGraphResource handle)
	{
		return entries_[nodes_[handle].entryIndex];
	}

	template<typename T>
	T& data(RenderGraphResource handle)
	{
		return std::get<T>(entry(handle).data);
	}

	wgpu::TextureFormat format(RenderGraphResource handle)
	{
		return data<RenderGraphTexture>(handle).desc.format;
	}

	void reset()
	{
		entries_.clear();
		nodes_.clear();
	}

private:
	uint32_t addEntry(std::string_view label,
	RenderGraphResourceType type, RenderGraphResourceData data)
	{
		entries_.push_back(RenderGraphResourceEntry{
			.label = std::string(label),
			.type = type,
			.data = std::move(data)
			});

		return static_cast<uint32_t>(entries_.size() - 1);
	}

	RenderGraphResource addNode(uint32_t entryIndex, uint32_t version)
	{
		nodes_.push_back(RenderGraphResourceNode{
			.entryIndex = entryIndex,
			.version = version
			});

		return static_cast<RenderGraphResource>(nodes_.size() - 1);
	}

	friend class RenderGraph;
	friend class RenderGraphBuilder;

	std::vector<RenderGraphResourceNode> nodes_;
	std::vector<RenderGraphResourceEntry> entries_;
};

} // namespace renderer
