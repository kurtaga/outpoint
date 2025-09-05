#pragma once

#include <vector>
#include <memory>
#include <iostream>
#include <functional>

#include "core/DG.hpp"
#include "rrc/Representation.hpp"
#include "rrc/Resource.hpp"

namespace rrc
{
	using Converter = std::function<void(Representation&, Representation&)>;

	template <IsRepresentation From, IsRepresentation To>
	using TypedConverter = std::function<void(From&, To&)>;

	// todo: no need for add and seed maybe? just on create and then its converting only 
	// - if doesnt exist, convert adds representation if possible
	class Registry
	{
	public:
		Registry() = default;
		~Registry() = default;

		// Converters
		template <IsRepresentation From, IsRepresentation To>
		void addConverter(TypedConverter<From, To> converter)
		{
			Converter erased =
				[converter](Representation& from, Representation& to)
				{
					converter(static_cast<From&>(from), static_cast<To&>(to));
				};

			conversion_.addEdge(typeid(From), typeid(To), erased);
		}

		// Resources
		// Named resource
		Resource& create(std::string name)
		{
			auto resource = std::make_unique<Resource>();
			Resource& ref = *resource;
			
			resources_.push_back(std::move(resource));
			
			nameToResource_[std::move(name)] = &ref;

			return ref;
		}

		// Anonymous (temporary) resource
		Resource& create()
		{
			resources_.emplace_back(std::make_unique<Resource>());
			return *resources_.back().get();
		}

		// Representations

		template <IsRepresentation R, typename... Args>
		R& add(const std::string& name, Args&&... args)
		{
			return add<R>(resource(name), std::forward<Args>(args)...);
		}

		template <IsRepresentation R, typename... Args>
		R& add(Resource& resource, Args&&... args)
		{
			return resource.add<R>(std::forward<Args>(args)...);
		}

		template <IsRepresentation R, typename... Args>
		R& seed(const std::string& name, Args&&... args)
		{
			return seed<R>(resource(name), std::forward<Args>(args)...);
		}

		template <IsRepresentation R, typename... Args>
		R& seed(Resource& resource, Args&&... args)
		{
			R& representation = add<R>(resource, std::forward<Args>(args)...);
			commit<R>(resource);

			return representation;
		}

		template <IsRepresentation R>
		void remove(std::string name)
		{
			return remove<R>(resource(name));
		}

		template <IsRepresentation R>
		void remove(Resource& resource)
		{
			resource.remove<R>();
		}
		
		template <IsRepresentation R>
		const R& read(std::string name)
		{
			return read<R>(resource(name));
		}

		template <IsRepresentation R>
		const R& read(Resource& resource)
		{
			return static_cast<const R&>(readAny(resource, typeid(R)));
		}

		// Runtime type access
		Representation& read(std::string name, std::type_index type)
		{
			return readAny(resource(name), type);
		}

		Representation& read(Resource& resource, std::type_index type)
		{
			return readAny(resource, type);
		}

		template <IsRepresentation R>
		void modify(std::string name, std::function<void(R&)> fn)
		{
			modify<R>(resource(name), fn);
		}

		template <IsRepresentation R>
		void modify(Resource& resource, std::function<void(R&)> fn)
		{
			R& representation = static_cast<R&>(readAny(resource, typeid(R)));

			fn(representation);

			commit<R>(resource);
		}

	private:
		Representation& readAny(Resource& resource, std::type_index type)
		{
			if (!isLatest(resource, type))
			{
				bool couldConvert = convert(resource, type);
				if (!couldConvert)
				{
					throw std::runtime_error("No conversion path found.");
				}
			}

			return resource.get(type);
		}

		template <IsRepresentation R>
		R& get(std::string name)
		{
			return get<R>(resource(name));
		}

		template <IsRepresentation R>
		R& get(Resource& resource)
		{
			return resource.get<R>();
		}

		template <IsRepresentation R>
		void commit(std::string name)
		{
			commit<R>(resource(name));
		}

		template <IsRepresentation R>
		void commit(Resource& resource)
		{
			uint32_t nextVersion = latestVersion(resource) + 1;

			resource.stamp<R>(nextVersion);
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
		bool isLatest(Resource& resource)
		{
			return isLatest(resource, typeid(R));
		}

		bool isLatest(Resource& resource, std::type_index type)
		{
			std::vector<std::type_index> latestTypes = latest(resource);

			return std::find(latestTypes.begin(), latestTypes.end(), type) != latestTypes.end();
		}

		Resource& resource(std::string name)
		{
			auto it = nameToResource_.find(name);
			if (it == nameToResource_.end())
			{
				throw std::runtime_error("Resource with that name does not exist: " + name);
			}

			return *it->second;
		}

		std::vector<std::unique_ptr<Resource>> resources_;
		std::unordered_map<std::string, Resource*> nameToResource_;

		core::DG<std::type_index, Converter> conversion_;
	};
}