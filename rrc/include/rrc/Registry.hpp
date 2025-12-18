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
	// Concepts (constraints)
	
	// Resource type concept
	template<typename T>
	concept ResourceType = std::derived_from<T, IResource>;

	// Type-erased resource handles
	template<typename T>
	concept ResourceOrVoidType = std::same_as<T, void> || std::derived_from<T, IResource>;

	// Traits (compile-time checks used by concepts to constrain)
	
	// Hash trait, checks if type has a hash() method that returns size_t
	// TODO: const before T&
	template <typename Res>
	concept HasHash = requires(Res & res)
	{
		{ res.hash() } -> std::convertible_to<std::size_t>;
	};

	template <typename Res, typename Rep>
	concept HasRep = []<typename... Ts>(std::tuple<Ts...>*)
	{
		return (std::is_same_v<Rep, Ts> || ...);
	}
	(static_cast<typename Res::Representations*>(nullptr)); // TODO: understand this

	// Resource

	// Id
	using ResourceId = uint32_t;
	inline constexpr ResourceId InvalidId = std::numeric_limits<ResourceId>::max();

	// Control block for each resource in storage
	struct ResourceControlBlock
	{
		std::unique_ptr<IResource> resource;
		// We enforce reference counting to prevent dangling handles,
		// when a resource is cached and multiple handle instances point to it.
		// If one of them would be destroyed manually, others would dangle.
		// Thus we only destroy resource when the last handle goes out of scope (RAII),
		// and reference count reaches zero.
		uint32_t refCount = 0; // reference count
	};

	// Identity
	struct ResourceIdentity
	{
		std::type_index type;
		std::size_t hash;

		bool operator==(const ResourceIdentity& other) const
		{
			return type == other.type && hash == other.hash;
		}
	};

	struct ResourceIdentityHasher
	{
		std::size_t operator()(const ResourceIdentity& key) const noexcept
		{
			std::size_t h1 = key.type.hash_code();
			std::size_t h2 = key.hash;

			// standard hash combine
			return h1 ^ (h2 + 0x9e3779b97f4a7c15ULL + (h1 << 6) + (h1 >> 2));
		}
	};

	// Resource handle

	class Registry; // forward declare for ResourceHandle

	// RAII resource handle
	// Caching can result in multiple handles referencing the same resource
	// so we can not destroy one of them manually, as that would make others dangling.
	// This is why we introduce reference counting with acquire() and release().
	template <ResourceOrVoidType Res>
	struct ResourceHandle
	{
		ResourceId id = InvalidId; // default to invalid
		Registry* registry = nullptr;

		ResourceHandle() = default;

		ResourceHandle(ResourceId id_, Registry* registry_)
			: id(id_), registry(registry_)
		{
			if (registry && id != InvalidId)
			{
				registry->acquire(id);
			}
		}

		// Copy constructor
		ResourceHandle(const ResourceHandle& other)
			: id(other.id), registry(other.registry)
		{
			if (registry && id != InvalidId)
			{
				registry->acquire(id);
			}
		}

		// Copy assignment
		ResourceHandle& operator=(const ResourceHandle& other)
		{
			if (this == &other)
			{
				return *this;
			}

			// Release what we currently own
			if (registry && id != InvalidId)
			{
				registry->release(id);
			}

			// Copy new ownership
			id = other.id;
			registry = other.registry;

			// Acquire new resource
			if (registry && id != InvalidId)
			{
				registry->acquire(id);
			}

			return *this;
		}

		// TODO: appearently the code snippet below is equivalent, but better
		// ResourceHandle& operator=(ResourceHandle other)
		// {
		// 	 std::swap(id, other.id);
		//	 std::swap(registry, other.registry);
		//	 return *this;
		// }

		// Move constructor
		ResourceHandle(ResourceHandle&& other) noexcept
			: id(other.id), registry(other.registry)
		{
			other.id = InvalidId;
			other.registry = nullptr;
		}

		// Move assignment
		ResourceHandle& operator=(ResourceHandle&& other)
		{
			if (this == &other)
			{
				return *this;
			}

			// Release current
			if (registry && id != InvalidId)
			{
				registry->release(id);
			}

			// Steal ownership
			id = other.id;
			registry = other.registry;

			other.id = InvalidId;
			other.registry = nullptr;

			return *this;
		}

		~ResourceHandle()
		{
			if (registry && id != InvalidId)
			{
				registry->release(id);
			}
		}

		bool valid() const { return id != InvalidId; }

		explicit operator bool() const { return valid(); }

		// Cast to type-erased version
		operator ResourceHandle<void>() const
		{
			return ResourceHandle<void>{ id, registry };
		}
	};

	// Delete the convert fallback, to get compile time error
	template<typename From, typename To, typename... Args>
	void convert(const From&, To&, Args&&...) = delete;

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
				ResourceIdentity identity{ std::type_index(typeid(Res)), resource->hash()};

				// Check if resource already exists in cache
				auto it = cache_.find(identity);
				if (it != cache_.end())
				{
					// In cache

					return makeHandle<Res>(it->second);
				}

				// Not yet in cache

				ResourceId id = nextId_++;

				storage_.emplace(id, ResourceControlBlock{ std::move(resource) }); // store in storage
				cache_.emplace(identity, id); // store in cache

				return makeHandle<Res>(id);
			}
			else
			{
				// Cache policy is disabled

				ResourceId id = nextId_++;

				storage_.emplace(id, ResourceControlBlock{ std::move(resource) }); // store in storage

				return makeHandle<Res>(id);
			}
		}

		//template <ResourceType Res>
		//void destroy(ResourceHandle<Res> handle)
		//{
		//	// Remove from storage
		//	storage_.erase(handle.id);

		//	// Check resource cache policy
		//	if constexpr (ResourcePolicy<Res>::cache::value)
		//	{
		//		// Remove from cache 
		//		for (auto it = cache_.begin(); it != cache_.end(); )
		//		{
		//			if (it->second == handle.id)
		//			{
		//				it = cache_.erase(it);
		//			}
		//			else {
		//				it++;
		//			}
		//		}
		//	}
		//}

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

			return dynamic_cast<Res*>(it->second.resource.get()) != nullptr;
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
			if (dynamic_cast<Res*>(it->second.resource.get()) == nullptr)
			{
				throw std::runtime_error("Resource handle type mismatch");
			}

			return makeHandle<Res>(handle.id);
		}

		void acquire(ResourceId id)
		{
			auto& entry = storage_.at(id);
			entry.refCount++;
		}

		void release(ResourceId id)
		{
			auto it = storage_.find(id);
			if (it == storage_.end())
			{
				return;
			}

			auto& entry = it->second;

			entry.refCount--;

			if (entry.refCount == 0)
			{
				// Remove from cache
				for (auto c = cache_.begin(); c != cache_.end(); )
				{
					if (c->second == id)
					{
						c = cache_.erase(c);
					}
					else
					{
						c++;
					}
				}
				
				// Remove from storage
				storage_.erase(it);
			}
		}

	private:
		template <ResourceType Res>
		ResourceHandle<Res> makeHandle(ResourceId id)
		{
			return ResourceHandle<Res>{ id, this };
		}

		template <ResourceType Res>
		Res& resolveHandle(ResourceHandle<Res> handle) const
		{
			auto it = storage_.find(handle.id);
			if (it == storage_.end())
			{
				throw std::runtime_error("Invalid resource handle");
			}

			Res* ptr = dynamic_cast<Res*>(it->second.resource.get());
			if (!ptr)
			{
				throw std::runtime_error("Resource handle type mismatch");
			}

			return *ptr;
		}

		ResourceId nextId_ = 0;

		std::unordered_map<ResourceId, ResourceControlBlock> storage_;

		std::unordered_map<ResourceIdentity, ResourceId, ResourceIdentityHasher> cache_;
	};

}

