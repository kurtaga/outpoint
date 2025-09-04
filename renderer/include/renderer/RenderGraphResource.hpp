#pragma once

#include <string>
#include <typeindex>

namespace renderer
{
	struct ResourceHandle
	{
		std::string name;
		std::type_index type;

		bool operator==(const ResourceHandle& other) const noexcept
		{
			return name == other.name && type == other.type;
		}
	};

	enum class ResourceAccess
	{
		Read,
		Write
	};
}

namespace std
{
	template <>
	struct hash<renderer::ResourceHandle>
	{
		size_t operator()(const renderer::ResourceHandle& r) const noexcept {
			size_t h1 = std::hash<std::string>{}(r.name);
			size_t h2 = r.type.hash_code();
			// Combine hashes (simple but effective)
			return h1 ^ (h2 + 0x9e3779b9 + (h1 << 6) + (h1 >> 2));
		}
	};
}
