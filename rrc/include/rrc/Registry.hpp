#pragma once

#include <vector>
#include <memory>
#include <iostream>
#include <functional>

#include "rrc/Representation.hpp"
#include "rrc/Resource.hpp"
#include "rrc/DAG.hpp"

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

		template <IsRepresentation R>
		R& get(Resource& resource)
		{
			return resource.get<R>();
		}

		template <IsRepresentation R>
		R& read(Resource& resource)
		{
			// TODO: isLatest and convert both call latest()
			if (!isLatest<R>(resource))
			{
				convert(resource, typeid(R));
			}

			return resource.get<R>();
		}

		void convert(Resource& resource, std::type_index to)
		{
			std::vector<std::type_index> fromTypes = latest(resource);

			for (std::type_index from : fromTypes)
			{
				auto pathOpt = conversion_.findPath(from, to); // optional

				if (!pathOpt.has_value())
				{
					continue; // no path
				}

				std::vector<std::type_index> path = pathOpt.value(); 

				for (size_t i = 0; i < path.size() - 1; i++)
				{
					std::type_index fromType = path[i];
					std::type_index toType = path[i + 1];

					Representation& from = resource.get(fromType);
					Representation& to = resource.get(toType);

					const auto& edges = conversion_.adjacency().at(fromType);
					auto it = std::find_if(edges.begin(), edges.end(),
						[&](const auto& e)
						{
							return e.to == toType;
						}
					);

					if (it == edges.end())
					{
						throw std::runtime_error("Invalid converter along path.");
					}

					it->value(from, to);

					uint32_t fromVersion = resource.version(fromType);
					resource.stamp(toType, fromVersion);
				}
			}
		}

		template <IsRepresentation R>
		void touch(Resource& resource)
		{
			resource.touch<R>();

		}

		std::vector<std::type_index> latest(Resource& resource)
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

		template <IsRepresentation R>
		bool isLatest(Resource& resource)
		{
			std::vector<std::type_index> latestTypes = latest(resource);

			return std::find(latestTypes.begin(), latestTypes.end(), typeid(R)) != latestTypes.end();
		}

		template <IsRepresentation R>
		void remove(Resource& resource)
		{
			resource.remove<R>();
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
		rrc::DAG<std::type_index, Converter> conversion_;
	};
}