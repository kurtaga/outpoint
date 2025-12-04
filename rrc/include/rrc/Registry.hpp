#pragma once

#include <limits>
#include <concepts>
#include <memory>
#include <unordered_map>
#include <vector>
#include <typeindex>
#include <stdexcept>

#include "rrc/Resource.hpp"

namespace rrc
{
	// Resource type concept
	template<typename T>
	concept ResourceType = std::derived_from<T, IResource>;

	template<typename T>
	concept ResourceOrVoidType = std::same_as<T, void> || std::derived_from<T, IResource>;

	// Resource id
	using ResourceId = uint32_t;
	inline constexpr ResourceId InvalidId = std::numeric_limits<ResourceId>::max();

	// Hash type for caching
	using Hash = size_t;

	// Resource handle
	template <ResourceOrVoidType Res>
	struct ResourceHandle
	{
		ResourceId id = InvalidId; // default to invalid

		bool valid() const { return id != InvalidId; }
		explicit operator bool() const { return valid(); }

		// Cast to type-erased version
		operator ResourceHandle<void>() const { return { id }; }
	};

	// Type-erased resource handle
	template<>
	struct ResourceHandle<void>
	{
		ResourceId id = InvalidId;

		bool valid() const { return id != InvalidId; }
		explicit operator bool() const { return valid(); }
	};

	// Hash trait, checks if type has a hash() method that returns size_t
	// TODO: const before T&
	template <typename Res>
	concept HasHash = requires(Res & t)
	{
		{ t.hash() } -> std::convertible_to<std::size_t>;
	};

	template <typename Res, typename Rep>
	concept HasRep = []<typename... Ts>(std::tuple<Ts...>*)
	{
		return (std::is_same_v<Rep, Ts> || ...);
	}
	(static_cast<typename Res::Representations*>(nullptr));

	template<typename From, typename To, typename... Args>
	void convert(const From&, To&, Args&&...);

	class Registry
	{
	public:
		template <ResourceType Res, typename Rep, typename... Args>
		requires HasRep<Res, Rep>
		ResourceHandle<Res> create(Args&&... args)
		{
			auto resource = std::make_unique<Res>();
			resource->add<Rep>(std::forward<Args>(args)...);

			// Check resource's cache policy
			if constexpr (ResourcePolicy<Res>::cache::value)
			{
				// Cache policy is enabled

				// Ensure resource has hash() method
				static_assert(HasHash<Res>,
					"Cacheable resources must implement hash()");

				// Compute hash
				Hash hash = resource->hash();

				// Check if resource already exists in cache
				auto it = cache_.find(hash);
				if (it != cache_.end())
				{
					// In cache

					return makeHandle<Res>(it->second);
				}

				// Not in cache

				ResourceId id = nextId_++;
				cache_[hash] = id; // store in cache
				storage_[id] = std::move(resource); // store in storage

				return makeHandle<Res>(id);
			}
			else
			{
				// Cache policy is disabled

				ResourceId id = nextId_++;
				storage_[id] = std::move(resource); // store in storage
				return makeHandle<Res>(id);
			}
		}

		template <ResourceType Res>
		void destroy(ResourceHandle<Res> handle)
		{
			// Remove from storage
			storage_.erase(handle.id);

			// Check resource cache policy
			if constexpr (ResourcePolicy<Res>::cache::value)
			{
				// Remove from cache 
				for (auto it = cache_.begin(); it != cache_.end(); )
				{
					if (it->second == handle.id)
					{
						it = cache_.erase(it);
					}
					else {
						it++;
					}
				}
			}
		}

		template <typename Rep, ResourceType Res>
		Rep& get(ResourceHandle<Res> handle)
		{
			Res& resource = resolveHandle<Res>(handle);

			if (resource.has<Rep>())
			{
				return resource.get<Rep>();
			}

			return resource.add<Rep>();
		}

		template <typename Rep, ResourceType Res>
		void remove(ResourceHandle<Res> handle)
		{
			Res& resource = resolveHandle<Res>(handle);

			if (resource.has<Rep>())
			{
				resource.remove<Rep>();
			}
		}

		template<typename Rep, ResourceType Res>
		bool has(ResourceHandle<Res> handle) const
		{
			Res& resource = resolveHandle<Res>(handle);
			return resource.has<Rep>();
		}

		// TODO: add a parameter to converters as to know when its first created?
		// Or deal with that in another clever way.
		template<typename From, typename To, ResourceType Res, typename... Args>
		void convert(ResourceHandle<Res> handle, Args&&... args)
		{
			Res& resource = resolveHandle(handle);

			using rrc::convert;

			if (!resource.has<From>())
			{
				throw std::runtime_error("Attempting to convert from unexisting representation");
			}

			From& from = get<From>(handle);


			// TODO: code below default constructs To, then it is filled by convert.
			// Must optimize to avoid forcing default construction.
			// Think about how to do that nicely (e.g. another make() function)
			if (!resource.has<To>())
			{
				resource.add<To>();
			}

			To& to = resource.get<To>();

			convert(from, to, std::forward<Args>(args)...);
		}

		template<ResourceType Res>
		bool is(ResourceHandle<void> handle)
		{
			auto it = storage_.find(handle.id);
			if (it == storage_.end())
			{
				throw std::runtime_error("Invalid resource handle");
			}

			return dynamic_cast<Res*>(it->second.get()) != nullptr;
		}

		template<ResourceType Res>
		ResourceHandle<Res> cast(ResourceHandle<void> handle)
		{
			auto it = storage_.find(handle.id);
			if (it == storage_.end())
			{
				throw std::runtime_error("Invalid resource handle");
			}

			// Check runtime type
			if (dynamic_cast<Res*>(it->second.get()) == nullptr)
			{
				throw std::runtime_error("Resource handle type mismatch");
			}

			return makeHandle<Res>(handle.id);
		}

	private:
		template <ResourceType Res>
		ResourceHandle<Res> makeHandle(ResourceId id)
		{
			return ResourceHandle<Res>{ id };
		}

		template <ResourceType Res>
		Res& resolveHandle(ResourceHandle<Res> handle) const
		{
			auto it = storage_.find(handle.id);
			if (it == storage_.end())
			{
				throw std::runtime_error("Invalid resource handle");
			}

			Res* ptr = dynamic_cast<Res*>(it->second.get());
			if (!ptr)
			{
				throw std::runtime_error("Resource handle type mismatch");
			}

			return *ptr;
		}

		ResourceId nextId_ = 0;
		std::unordered_map<ResourceId, std::unique_ptr<IResource>> storage_;
		std::unordered_map<Hash, ResourceId> cache_;
	};

}

