#pragma once

#include <functional>
#include <filesystem>
#include <memory>
#include <unordered_map>
#include <utility>

namespace engine
{

// NOTE: we did not use this "Asset" alias in this file to make code easier
// to understand, as there are both weak and shared pointers present.
// However, outside this file, "Asset" should be preferred over shared::ptr.
template<typename A>
using AssetHandle = std::shared_ptr<A>;

// Asset is for now assumed to be something
// with a disk storage (identified by a file system path).
template<typename A>
using AssetLoader =
	std::function<std::shared_ptr<A>(const std::filesystem::path& path)>;

template<typename A>
class Assets
{
public:
	explicit Assets(AssetLoader<A> loader)
		: loader_(std::move(loader))
	{
	}

	std::shared_ptr<A> load(const std::filesystem::path& path)
	{
		const std::filesystem::path key = normalize(path);

		if (auto it = assets_.find(key); it != assets_.end())
		{
			// Found the asset in cache.

			// Try to convert weak pointer to shared pointer.
			std::shared_ptr<A> asset = it->second.lock();

			// Convertion will succeed if the ref. count is greater than 0,
			// meaning someone is still holding it alive.
			if (asset)
			{
				// In case someone is holding it alive, return it.
				return asset;
			}
		}

		std::shared_ptr<A> asset = loader_(key);

		// Explicitly convert to weak pointer (for readers clarity)
		// and store it.
		assets_.insert_or_assign(key, std::weak_ptr<A>{asset});

		return asset;
	}

	std::shared_ptr<A> loadPersistent(const std::filesystem::path& path)
	{
		std::shared_ptr<A> asset = load(path);

		persistentAssets_.insert_or_assign(normalize(path), asset);

		return asset;
	}

	std::shared_ptr<A> reload(const std::filesystem::path& path)
	{
		const std::filesystem::path key = normalize(path);

		std::shared_ptr<A> fresh = loader_(key);

		if (auto it = assets_.find(key); it != assets_.end())
		{
			std::shared_ptr<A> existing = it->second.lock();

			if (existing)
			{
				*existing = std::move(*fresh); // in-place

				return existing;
			}

		}

		assets_.insert_or_assign(key, fresh);

		return fresh;
	}

private:
	static std::filesystem::path normalize(const std::filesystem::path& path)
	{
		return path.lexically_normal();
	}

	AssetLoader<A> loader_;

	std::unordered_map<std::filesystem::path, std::weak_ptr<A>> assets_;
	std::unordered_map<std::filesystem::path,
		std::shared_ptr<A>> persistentAssets_;
};

} // namespace engine