#pragma once

#include <cstddef>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace core
{

template<typename ResourceType>
struct Asset
{
	std::size_t id = 0;
	std::shared_ptr<ResourceType> resource;

	explicit operator bool() const noexcept { return resource != nullptr; }

	ResourceType& operator*() const { return *resource; }
	ResourceType* operator->() const { return resource.get(); }
};

// An asset is identified by a uri string.
// What the uri means and how its bytes are fetched
// is entirely the loader's business.
template<typename AssetLoaderType>
class Assets
{
public:
	// TODO: load() is variadic, so we can not deduce the
	// produced type from the call. Instead we read the loader's
	// declared Result (same as core/Cache.hpp).
	// Thus research for options do to deduce automatically.
	// using Result = std::invoke_result_t<AssetLoaderType, std::string_view>;
	using Resource = typename AssetLoaderType::Result;

	explicit Assets(AssetLoaderType loader)
		: loader_(std::move(loader))
	{
	}

	template<typename... Args>
	Asset<Resource> load(std::string_view uri, Args&&... args)
	{
		// TODO: deep dive strings if this is idiomatic principle
		// (string_view as parameter, then allocate actual string).
		const std::string key{uri};

		if (auto it = weakAssets_.find(key); it != weakAssets_.end())
		{
			// Found in cache, try to revive the weak pointer.
			std::shared_ptr<Resource> asset = it->second.lock();

			// Succeeds if someone still holds the asset alive.
			if (asset)
			{
				return Asset<Resource>{
					.id = id(key),
					.resource = asset,
				};
			}
		}

		std::shared_ptr<Resource> asset = std::make_shared<Resource>(
			loader_(uri, std::forward<Args>(args)...));

		weakAssets_.insert_or_assign(key, std::weak_ptr<Resource>{asset});

		return Asset<Resource>{
			.id = id(key),
			.resource = asset,
		};
	}

	template<typename... Args>
	Asset<Resource> loadPersistent(std::string_view uri, Args&&... args)
	{
		Asset<Resource> asset = load(uri, std::forward<Args>(args)...);

		const std::string key{uri};

		persistentAssets_.insert_or_assign(key, asset.resource);

		return asset;
	}

	template<typename... Args>
	Asset<Resource> reload(std::string_view uri, Args&&... args)
	{
		const std::string key{uri};

		Resource fresh = loader_(uri, std::forward<Args>(args)...);

		if (auto it = weakAssets_.find(key); it != weakAssets_.end())
		{
			std::shared_ptr<Resource> existing = it->second.lock();

			if (existing)
			{
				*existing = std::move(fresh); // in-place

				return Asset<Resource>{
					.id = id(key),
					.resource = existing,
				};
			}
		}

		std::shared_ptr<Resource> resource =
			std::make_shared<Resource>(std::move(fresh));

		weakAssets_.insert_or_assign(key, resource);

		return Asset<Resource>{
			.id = id(key),
			.resource = resource,
		};
	}

	// Access the map of persistently loaded assets.
	// Weak assets make no sense to iterate, as they might already be dead.
	[[nodiscard]] const std::unordered_map<std::string,
		std::shared_ptr<Resource>>&
	persistent() const
	{
		return persistentAssets_;
	}

private:
	// ResourceType stable id per distinct uri (assigned once, reused forever).
	std::size_t id(const std::string& uri)
	{
		const auto [it, inserted] = ids_.try_emplace(uri, nextId_);
		if (inserted)
		{
			nextId_++;
		}

		return it->second;
	}

	AssetLoaderType loader_;

	std::size_t nextId_ = 0;
	std::unordered_map<std::string, std::size_t> ids_;
	std::unordered_map<std::string, std::weak_ptr<Resource>> weakAssets_;
	// TODO: how to format below nicely to multiple lines.
	// Figure this out when you have code style refactoring.
	std::unordered_map<std::string, std::shared_ptr<Resource>>
		persistentAssets_;
};

} // namespace core
