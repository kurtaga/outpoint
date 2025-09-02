#pragma once

#include <vector>
#include <memory>
#include <iostream>
#include <functional>

#include "rrc/Representation.hpp"
#include "rrc/Resource.hpp"
#include "rrc/DG.hpp"

namespace rrc
{
	using Converter = std::function<void(Representation&, Representation&)>;

	template <IsRepresentation From, IsRepresentation To>
	using TypedConverter = std::function<void(From&, To&)>;

	class Registry
	{
	public:
		Registry() = default;
		~Registry() = default;

		// Resources
		Resource& create()
		{
			resources_.emplace_back(std::make_unique<Resource>());
			return *resources_.back().get();
		}

		// Representations
		template <IsRepresentation R, typename... Args>
		R& add(Resource& resource, Args&&... args)
		{
			return resource.add<R>(std::forward<Args>(args)...);
		}

		template <IsRepresentation R, typename... Args>
		R& seed(Resource& resource, Args&&... args)
		{
			R& representation = resource.add<R>(std::forward<Args>(args)...);

			touch<R>(resource);

			return representation;
		}

		template <IsRepresentation R>
		void remove(Resource& resource)
		{
			resource.remove<R>();
		}

		template <IsRepresentation R>
		R& get(Resource& resource)
		{
			return resource.get<R>();
		}

		template <IsRepresentation R>
		R& read(Resource& resource)
		{
			// TODO: isLatest() and convert() both call latest()
			if (!isLatest<R>(resource))
			{
				bool couldConvert = convert(resource, typeid(R));

				if (!couldConvert)
				{
					std::cout << "couldnt read to " << typeid(R).name() << std::endl;
					throw std::runtime_error("No conversion path found.");
				}
			}

			return resource.get<R>();
		}

		bool convert(Resource& resource, std::type_index toType)
		{
			std::vector<std::type_index> fromTypes = latest(resource);

			for (std::type_index from : fromTypes)
			{
				auto pathOpt = conversion_.findPath(from, toType); // optional

				if (!pathOpt.has_value())
				{
					continue; // no path
				}

				std::vector<std::type_index> path = pathOpt.value();

				for (size_t i = 0; i < path.size() - 1; i++)
				{
					std::type_index currentType = path[i];
					std::type_index nextType = path[i + 1];

					Representation& current = resource.get(currentType);
					Representation& next = resource.get(nextType);

					const auto& edges = conversion_.adjacency().at(currentType);
					auto it = std::find_if(edges.begin(), edges.end(),
						[&](const auto& e)
						{
							return e.to == nextType;
						}
					);

					if (it == edges.end())
					{
						throw std::runtime_error("Invalid converter along path.");
					}

					it->value(current, next);

					uint32_t currentVersion = resource.version(currentType);
					resource.stamp(nextType, currentVersion);

					if (nextType == toType)
					{
						return true; // successfull
					}
				}
			}

			return false;
		}

		template <IsRepresentation R>
		void touch(Resource & resource)
		{
			uint32_t nextVersion = latestVersion(resource) + 1;

			resource.stamp<R>(nextVersion);
		}

		std::vector<std::type_index> latest(Resource & resource)
		{
			std::vector<std::type_index> result;
			uint32_t latestVersion = 0;

			for (const auto& [type, version] : resource.versions())
			{
				if (version > latestVersion)
				{
					latestVersion = version;
					result.clear();
					result.push_back(type);
				}
				else if (version == latestVersion)
				{
					result.push_back(type);
				}
			}

			return result;
		}

		uint32_t latestVersion(Resource & resource)
		{
			uint32_t result = 0;

			for (const auto& [type, version] : resource.versions())
			{
				result = std::max(result, version);
			}

			return result;
		}

		template <IsRepresentation R>
		bool isLatest(Resource & resource)
		{
			std::vector<std::type_index> latestTypes = latest(resource);

			return std::find(latestTypes.begin(), latestTypes.end(), typeid(R)) != latestTypes.end();
		}

		// Converters
		template <IsRepresentation From, IsRepresentation To>
		void registerConverter(TypedConverter<From, To> converter)
		{
			Converter erased =
				[converter](Representation& from, Representation& to)
				{
					converter(static_cast<From&>(from), static_cast<To&>(to));
				};

			conversion_.addEdge(typeid(From), typeid(To), erased);
		}

	private:
		std::vector<std::unique_ptr<Resource>> resources_;
		rrc::DG<std::type_index, Converter> conversion_;
	};
}