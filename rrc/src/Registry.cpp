#include "rrc/Registry.hpp"

#include <stdexcept>
#include <algorithm> 

namespace rrc
{
	Representation& Registry::get(std::string name, std::type_index type)
	{
		return getOrConvert(resource(name), type);
	}

	Representation& Registry::get(Resource& resource, std::type_index type)
	{
		return getOrConvert(resource, type);
	}

	Resource& Registry::resource(std::string name)
	{
		auto it = nameToResource_.find(name);
		if (it == nameToResource_.end())
		{
			throw std::runtime_error("Resource with that name does not exist: " + name);
		}

		return *it->second;
	}

	Representation& Registry::getOrConvert(Resource& resource, std::type_index type)
	{
		if (!(resource.has(type) && isLatest(resource, type)))
		{
			bool couldConvert = convert(resource, type);
			if (!couldConvert)
			{
				throw std::runtime_error("No conversion path found.");
			}
		}

		return resource.get(type);
	}

	bool Registry::convert(Resource& resource, std::type_index toType)
	{
		auto [latestVersion, fromTypes] = latest(resource);

		for (std::type_index from : fromTypes)
		{
			auto pathOpt = conversionGraph_.findPath(from, toType); // optional

			if (!pathOpt.has_value())
			{
				continue; // no path
			}

			auto path = pathOpt.value();

			for (size_t i = 0; i < path.size(); i++)
			{
				std::type_index currentType = path[i].from;
				std::type_index nextType = path[i].to;

				Representation& current = resource.get(currentType);

				// Add representation to resource if it doesn't exist yet
				if (!resource.has(nextType))
				{
					auto rep = factories_.at(nextType)();
					resource.add(nextType, std::move(rep));
				}
				Representation& next = resource.get(nextType);

				// Convert
				path[i].value(current, next);

				// Stamp with newer version
				resource.stamp(nextType, latestVersion);

				if (nextType == toType)
				{
					return true; // success
				}
			}
		}

		return false;
	}

	std::pair<uint32_t, std::vector<std::type_index>> Registry::latest(Resource& resource)
	{
		uint32_t latestVersion = 0;
		std::vector<std::type_index> types;

		for (const auto& [type, version] : resource.versions())
		{
			if (version > latestVersion)
			{
				latestVersion = version;
				types.clear();
				types.push_back(type);
			}
			else if (version == latestVersion)
			{
				types.push_back(type);
			}
		}

		return { latestVersion, std::move(types) };
	}

	bool Registry::isLatest(Resource& resource, std::type_index type)
	{
		auto [latestVersion, _] = latest(resource);

		return resource.version(type) == latestVersion;
	}
}