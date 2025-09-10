#pragma once

#include <memory>
#include <unordered_map>
#include <vector>
#include <utility>
#include <functional>
#include <typeindex>
#include <cstdint>

#include "core/DG.hpp"
#include "rrc/Representation.hpp"
#include "rrc/Resource.hpp"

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

		template <IsRepresentation From, IsRepresentation To>
		void addConverter(TypedConverter<From, To> converter)
		{
			// Make TypedConverter a type-erased function
			Converter typeErased =
				[converter](Representation& from, Representation& to)
				{
					converter(static_cast<From&>(from), static_cast<To&>(to));
				};

			// Add the converter into the directed graph of converters
			conversionGraph_.addEdge(typeid(From), typeid(To), typeErased);

			// Ensure we have a factory for the "To" type, which lets the registry
			// create an instance of "To", if one does not already exist
			// TODO: is this really the right solution to this problem?
			if (!factories_.contains(typeid(To)))
			{
				factories_[typeid(To)] = []() -> std::unique_ptr<Representation> 
					{
						//std::cout << "Lazly added " << typeid(To).name() << " representation" << std::endl;
						return std::make_unique<To>();
					};
			}
		}

		// Create named resource
		template <IsRepresentation R, typename... Args>
		R& create(std::string name, Args&&... args)
		{
			// Can not use make_unique as resource ctor is private
			auto resource = std::unique_ptr<Resource>(new Resource());
			Resource& reference = *resource;

			resources_.push_back(std::move(resource));

			reference.add<R>(std::forward<Args>(args)...);

			nameToResource_[std::move(name)] = &reference;

			return reference.get<R>();;
		}

		// Create anonymous resource
		template <IsRepresentation R, typename... Args>
		R& createAnonymous(Args&&... args)
		{
			// Can not use make_unique as resource ctor is private
			auto resource = std::unique_ptr<Resource>(new Resource());
			Resource& reference = *resource;

			resources_.push_back(std::move(resource));

			reference.add<R>(std::forward<Args>(args)...);

			return reference.get<R>();;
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
		const R& get(std::string name)
		{
			return static_cast<const R&>(getOrConvert(resource(name), typeid(R)));
		}

		template <IsRepresentation R>
		const R& get(Resource& resource)
		{
			return static_cast<const R&>(getOrConvert(resource, typeid(R)));
		}

		// Runtime type get access
		Representation& get(std::string name, std::type_index type);

		Representation& get(Resource& resource, std::type_index type);

		template <IsRepresentation R>
		R& update(std::string name, std::function<void(R&)> fn)
		{
			return update<R>(resource(name), fn);
		}

		template <IsRepresentation R>
		R& update(Resource& resource, std::function<void(R&)> fn)
		{
			R& representation = static_cast<R&>(getOrConvert(resource, typeid(R)));

			fn(representation);

			commit(resource, typeid(R));

			return resource.get<R>();
		}

		template <IsRepresentation R>
		void commit(std::string name)
		{
			commit(resource(name), typeid(R));
		}

		template <IsRepresentation R>
		void commit(Resource& resource)
		{
			commit(resource, typeid(R));
		}

		void commit(std::string name, std::type_index type)
		{
			commit(resource(name), type);
		}

		void commit(Resource& resource, std::type_index type)
		{
			auto [latestVersion, _] = latest(resource);

			uint32_t nextVersion = latestVersion + 1;

			resource.stamp(type, nextVersion);
		}

		std::pair<uint32_t, std::vector<std::type_index>> latest(std::string name)
		{
			return latest(resource(name));
		}

		// Get all representations that are latest version, used in convert
		std::pair<uint32_t, std::vector<std::type_index>> latest(Resource& resource);

	private:
		template <IsRepresentation R>
		bool isLatest(Resource& resource)
		{
			return isLatest(resource, typeid(R));
		}



		bool isLatest(Resource& resource, std::type_index type);

		Representation& getOrConvert(Resource& resource, std::type_index type);

		bool convert(Resource& resource, std::type_index toType);

		// Name to resource
		Resource& resource(std::string name);

		std::vector<std::unique_ptr<Resource>> resources_;
		std::unordered_map<std::string, Resource*> nameToResource_;

		core::DG<std::type_index, Converter> conversionGraph_;
		std::unordered_map<std::type_index, std::function<std::unique_ptr<Representation>()>> factories_;
	};
}