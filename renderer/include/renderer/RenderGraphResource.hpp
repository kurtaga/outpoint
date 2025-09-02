#pragma once

#include <string>
#include <typeindex>

namespace renderer
{

	enum class ResourceGraphResourceAccess
	{
		Read,
		Write
	};

	struct RenderGraphResource
	{
		std::string name;
		std::type_index type;

		bool operator==(const RenderGraphResource& other) const noexcept
		{
			return name == other.name && type == other.type;
		}
	};
}

namespace std {
	template<>
	struct hash<renderer::RenderGraphResource> {
		size_t operator()(const renderer::RenderGraphResource& h) const noexcept {
			size_t seed = 0;
			seed ^= std::hash<std::string>{}(h.name) + 0x9e3779b9 + (seed << 6) + (seed >> 2);
			seed ^= h.type.hash_code() + 0x9e3779b9 + (seed << 6) + (seed >> 2);
			return seed;
		}
	};
}
