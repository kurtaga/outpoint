#pragma once

#include <string>
#include <typeindex>

namespace renderer
{
	struct Resource
	{
		std::string name;
		std::type_index type;

		// Default constructor
		Resource()
			: name{}, type(typeid(void))
		{
		}

		ResourceId(std::string n, std::type_index t)
			: name(std::move(n)), type(t)
		{
		}

		bool operator==(const ResourceId& other) const noexcept
		{
			return name == other.name && type == other.type;
		}
	};

	struct TextureResource : public Resource
	{
		renderer::Texture& texture;
	};

	struct BufferResource : public Resource
	{
		renderer::Buffer& buffer;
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
	struct hash<renderer::ResourceId>
	{
		size_t operator()(const renderer::ResourceId& r) const noexcept
		{
			size_t h1 = std::hash<std::string>{}(r.name); // hash the name
			size_t h2 = r.type.hash_code(); // built-in

			constexpr size_t magic = 0x9e3779b9; // fractional part of the golder ratio in hex

			return h1 ^ (h2 + magic + (h1 << 6) + (h1 >> 2));
		}
	};
}