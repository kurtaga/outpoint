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
	// Fallback converter that triggers in compile time if no specialization is found
	template<typename From, typename To, typename... Args>
	void convert(const From&, To&, Args&&...)
	{
		static_assert(sizeof(From) == 0, "No converter available for these types and parameters");
	}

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

	// Hash trait, checks if T has a hash() method that returns size_t
	// TODO: const before T&
	template <typename Res>
	concept HasHash = requires(Res & t) {
		{ t.hash() } -> std::convertible_to<std::size_t>;
	};

	template <typename Res, typename Rep>
	concept HasRep = []<typename... Ts>(std::tuple<Ts...>*) {
		return (std::is_same_v<Rep, Ts> || ...);
	}(static_cast<typename Res::Representations*>(nullptr));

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
			Res* resource = resolveHandle<Res>(handle);

			if (resource->has<Rep>())
			{
				return resource->get<Rep>();
			}

			return resource->add<Rep>();
		}

		template <typename Rep, ResourceType Res>
		void remove(ResourceHandle<Res> handle)
		{
			Res* resource = resolveHandle<Res>(handle);

			if (resource->has<Rep>())
			{
				resource->remove<Rep>();
			}
		}

		template<typename Rep, ResourceType Res>
		bool has(ResourceHandle<Res> handle) const
		{
			Res* resource = resolveHandle<Res>(handle);
			return resource->has<Rep>();
		}

		template<typename From, typename To, ResourceType Res, typename... Args>
		void convert(ResourceHandle<Res> handle, Args&&... args)
		{
			Res* resource = resolveHandle(handle);

			using rrc::convert;

			if (!resource->has<To>())
			{
				resource->add<To>();
			}

			To& existing = resource->get<To>();
			convert(get<From>(handle), existing, std::forward<Args>(args)...);

			//To tmp; // build locally
			//convert(get<From>(handle), tmp, std::forward<Args>(args)...);

			//if (!resource->has<To>())
			//{
			//	// First time, create new representation
			//	resource->add<To>(std::move(tmp));
			//}
			//else {
			//	// Already exists, overwrite in place
			//	resource->get<To>() = std::move(tmp);
			//}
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
		ResourceHandle<Res> castHandle(ResourceHandle<void> handle)
		{
			auto it = storage_.find(handle.id);
			if (it == storage_.end())
			{
				throw std::runtime_error("Invalid resource handle");
			}

			// Check runtime type
			if (dynamic_cast<Res*>(it->second.get()) == nullptr)
			{
				throw std::runtime_error("Resource handle cast mismatch");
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
		Res* resolveHandle(ResourceHandle<Res> handle) const
		{
			auto it = storage_.find(handle.id);
			if (it == storage_.end())
			{
				throw std::runtime_error("Invalid resource handle");
			}

			return dynamic_cast<Res*>(it->second.get());
		}

		ResourceId nextId_ = 0;
		std::unordered_map<ResourceId, std::unique_ptr<IResource>> storage_;
		std::unordered_map<Hash, ResourceId> cache_;
	};

}

