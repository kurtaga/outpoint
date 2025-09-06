#include "rrc/Resource.hpp"

#include <typeindex>
#include <stdexcept>

#include "rrc/Representation.hpp"

namespace rrc
{
	Representation& Resource::add(std::type_index type, std::unique_ptr<Representation> representation)
	{
		Representation& reference = *representation;

		representations_[type] = std::move(representation);
		versions_[type] = 0;

		return reference;
	}

	bool Resource::has(std::type_index type) const
	{
		return representations_.contains(type);
	}

	Representation& Resource::get(std::type_index type)
	{
		auto it = representations_.find(type);
		if (it == representations_.end())
		{
			throw std::runtime_error("Representation not found");
		}

		return *it->second.get();
	}

	void Resource::stamp(std::type_index type, uint32_t version)
	{
		versions_[type] = version;

	}

	uint32_t Resource::version(std::type_index type) const
	{
		auto it = versions_.find(type);
		if (it == versions_.end())
		{
			throw std::runtime_error("Version not found");
		}
		return it->second;
	}
}