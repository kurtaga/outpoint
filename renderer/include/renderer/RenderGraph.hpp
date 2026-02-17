#pragma once

#include <string>
#include <string_view>
#include <variant>
#include <vector>
#include <functional>

#include "renderer/Device.hpp"
#include "renderer/RenderGraphResource.hpp"
#include "renderer/RenderGraphTexture.hpp"
#include "renderer/detail/RenderGraphPass.hpp"

namespace renderer
{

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

class RenderGraphBuilder;

class RenderGraph
{
public:
	RenderGraph(Device& device)
		: device_(device)
	{
	}

	template<typename T>
	RenderGraphResource importResource(std::string_view label, T data)
	{
		uint32_t index = static_cast<uint32_t>(resources_.size());
		resources_.push_back(RenderGraphResourceEntry{
			.label = std::string(label),
			.type = RenderGraphResourceType::Imported,
			.data = std::move(data)
		});
		return index;
	}

	template<typename T>
	T& getResource(RenderGraphResource resource)
	{
		return std::get<T>(resources_[resource].data);
	}

	void addPass(std::string_view label,
		std::function<void(RenderGraphBuilder&)> setup,
		std::function<void()> execute);

	void compile();

	void execute();

private:
	friend class RenderGraphBuilder;

	Device& device_;
	std::vector<RenderGraphPass> passes_;
	std::vector<RenderGraphResourceEntry> resources_;
};

} // namespace renderer

#include "renderer/detail/RenderGraphBuilder.hpp"
