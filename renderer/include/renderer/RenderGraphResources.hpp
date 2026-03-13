#pragma once

#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "renderer/RenderGraphTexture.hpp"

namespace renderer
{

using RenderGraphResource = uint32_t;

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
	uint32_t readerCount = 0;
	RenderGraphResourceData data;
};

class RenderGraphResources
{
public:
	template<typename T>
	RenderGraphResource import(T data, std::string_view label = "")
	{
		uint32_t index = static_cast<uint32_t>(entries_.size());
		entries_.push_back(RenderGraphResourceEntry{
			.label = std::string(label),
			.type = RenderGraphResourceType::Imported,
			.data = std::move(data)
		});
		return index;
	}

	template<typename T>
	RenderGraphResource create(T data, std::string_view label = "")
	{
		uint32_t index = static_cast<uint32_t>(entries_.size());
		entries_.push_back(RenderGraphResourceEntry{
			.label = std::string(label),
			.type = RenderGraphResourceType::Transient,
			.data = std::move(data)
		});
		return index;
	}

	template<typename T>
	T& get(RenderGraphResource handle)
	{
		return std::get<T>(entries_[handle].data);
	}

private:
	friend class RenderGraph;
	friend class RenderGraphBuilder;

	std::vector<RenderGraphResourceEntry> entries_;
};

} // namespace renderer
