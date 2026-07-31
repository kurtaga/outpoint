#include "graphics/TextureCache.hpp"
#include "core/Hash.hpp"

namespace graphics
{

CachedTexture TextureCache::acquire(TextureKey key)
{
	const std::uint64_t id = core::Hasher<TextureKey>{}(key);

	// operator[] inserts an empty vector for a new key,
	// which is what we actually want in this case.
	std::vector<Entry>& entries = map_[id];

	for (Entry& entry : entries)
	{ 
		if (!entry.isInUse)
		{
			entry.isInUse = true;
			return entry.cachedTexture;
		}
	}

	wgpu::Texture texture = device_.createTexture(wgpu::TextureDescriptor{
		.label = key.label,
		.usage = key.usage,
		.dimension = key.dimension,
		.size = { key.width, key.height, key.depthOrArrayLayers },
		.format = key.format,
		.mipLevelCount = key.mipLevels,
		.sampleCount = key.sampleCount,
		});

	const CachedTexture cachedTexture{
		.id = nextId_++,
		.texture = texture,
		.view = texture.CreateView()
	};

	entries.push_back(Entry{
		.cachedTexture = cachedTexture,
		.isInUse = true,
		});

	return cachedTexture;
}

void TextureCache::sweep()
{
	auto it = map_.begin();
	while (it != map_.end())
	{
		std::vector<Entry>& entries = it->second;

		// Drop entries that weren't handed out this frame.
		std::erase_if(entries, [](const Entry& entry)
		{
				return !entry.isInUse;
		});

		// Release survivors so next frame's acquires can reuse them.
		for (Entry& entry : entries)
		{
			entry.isInUse = false;
		}

		if (entries.empty())
		{
			it = map_.erase(it);
		}
		else
		{
			it++;
		}
	}
}

} // namespace graphics

std::uint64_t core::Hasher<graphics::TextureKey>::operator()(
  const graphics::TextureKey& key) const
{
  std::uint64_t seed = 0;

  core::hash::field(seed, key.label);
  core::hash::field(seed, key.usage);
  core::hash::field(seed, key.dimension);
  core::hash::field(seed, key.width);
  core::hash::field(seed, key.height);
  core::hash::field(seed, key.depthOrArrayLayers);
  core::hash::field(seed, key.format);
  core::hash::field(seed, key.mipLevels);
  core::hash::field(seed, key.sampleCount);

  return seed;
}   