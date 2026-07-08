#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <type_traits>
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

// An asset is identified by a uri string.
// What the uri means and how its bytes are fetched
// is entirely the loader's business.
template<typename AssetLoader>
class Assets
{
public:
	using A = std::invoke_result_t<AssetLoader, std::string_view>;

	explicit Assets(AssetLoader loader)
		: loader_(std::move(loader))
	{
	}

	Asset<A> load(std::string_view uri)
	{
		const size_t id = std::hash<std::string_view>{}(uri);

		if (auto it = assets_.find(std::string(uri)); it != assets_.end())
		{
			// Found in cache, try to revive the weak pointer.
			std::shared_ptr<A> asset = it->second.lock();

			// Succeeds if someone still holds the asset alive.
			if (asset)
			{
				return Asset<A>{ .id = id, .resource = asset };
			}
		}

		std::shared_ptr<A> asset = std::make_shared<A>(loader_(uri));

		assets_.insert_or_assign(std::string(uri), std::weak_ptr<A>{ asset });

		return Asset<A>{ .id = id, .resource = asset };
	}

	Asset<A> loadPersistent(std::string_view uri)
	{
		Asset<A> asset = load(uri);

		persistentAssets_.insert_or_assign(std::string(uri), asset.resource);

		return asset;
	}

	Asset<A> reload(std::string_view uri)
	{
		const size_t id = std::hash<std::string_view>{}(uri);

		A fresh = loader_(uri);

		if (auto it = assets_.find(std::string(uri)); it != assets_.end())
		{
			std::shared_ptr<A> existing = it->second.lock();

			if (existing)
			{
				*existing = std::move(fresh); // in-place

				return Asset<A>{ .id = id, .resource = existing };
			}
		}

		std::shared_ptr<A> resource = std::make_shared<A>(std::move(fresh));

		assets_.insert_or_assign(std::string(uri), resource);

		return Asset<A>{ .id = id, .resource = resource };
	}

private:
	AssetLoader loader_;

	std::unordered_map<std::string, std::weak_ptr<A>> assets_;
	std::unordered_map<std::string, std::shared_ptr<A>> persistentAssets_;
};

} // namespace engine