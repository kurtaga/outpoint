#pragma once

#include <functional>
#include <filesystem>
#include <memory>
#include <unordered_map>
#include <utility>

namespace engine
{

template<typename A>
struct Asset
{
	size_t id = 0;
	std::shared_ptr<A> resource;

	A& operator*()  const { return *resource; }
	A* operator->() const { return resource.get(); }
};

// Asset is for now assumed to be something
// with a disk storage (identified by a file system path).
//
// Loader follows the EnTT loader convention: a callable stored by value
// (stateless loaders cost nothing) exposing
//   using result_type = std::shared_ptr<A>;
//   result_type operator()(const std::filesystem::path& path) const;
template<typename Loader>
class Assets
{
public:
	using A = typename Loader::result_type::element_type;

	Assets()
		: Assets(Loader{})
	{
	}

	explicit Assets(Loader loader)
		: loader_(std::move(loader))
	{
	}

	Asset<A> load(const std::filesystem::path& path)
	{
		const std::filesystem::path key = normalize(path);
		const size_t id = std::hash<std::filesystem::path>{}(key);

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
				return Asset<A>{ .id = id, .resource = asset };
			}
		}

		std::shared_ptr<A> asset = loader_(key);

		// Explicitly convert to weak pointer (for readers clarity)
		// and store it.
		assets_.insert_or_assign(key, std::weak_ptr<A>{asset});

		return Asset<A>{ .id = id, .resource = asset };
	}

	Asset<A> loadPersistent(const std::filesystem::path& path)
	{
		Asset<A> asset = load(path);

		persistentAssets_.insert_or_assign(normalize(path), asset.resource);

		return asset;
	}

	Asset<A> reload(const std::filesystem::path& path)
	{
		const std::filesystem::path key = normalize(path);
		const size_t id = std::hash<std::filesystem::path>{}(key);

		std::shared_ptr<A> fresh = loader_(key);

		if (auto it = assets_.find(key); it != assets_.end())
		{
			std::shared_ptr<A> existing = it->second.lock();

			if (existing)
			{
				*existing = std::move(*fresh); // in-place

				return Asset<A>{ .id = id, .resource = existing };
			}

		}

		assets_.insert_or_assign(key, fresh);

		return Asset<A>{ .id = id, .resource = fresh };
	}

private:
	static std::filesystem::path normalize(const std::filesystem::path& path)
	{
		return path.lexically_normal();
	}

	Loader loader_;

	std::unordered_map<std::filesystem::path, std::weak_ptr<A>> assets_;
	std::unordered_map<std::filesystem::path,
		std::shared_ptr<A>> persistentAssets_;
};

} // namespace engine
