#include "graphics/TextureCache.hpp"
#include "core/Hash.hpp"

namespace core
{

std::uint64_t Hasher<graphics::TextureKey>::operator()(
	const graphics::TextureKey& key) const
{
	HashBuilder builder;

	builder.combine(key.label);
	builder.combine(key.usage);
	builder.combine(key.dimension);
	builder.combine(key.width);
	builder.combine(key.height);
	builder.combine(key.depthOrArrayLayers);
	builder.combine(key.format);
	builder.combine(key.mipLevels);
	builder.combine(key.sampleCount);

	return builder.finalize();
}

} // namespace core

namespace graphics
{

CachedTexture TextureCache::acquire(TextureKey key)
{
	// operator[] inserts an empty vector for a new key,
	// which is what we actually want in this case.
	std::vector<Entry>& entries = map_[key];

	for (Entry& entry : entries)
	{
		if (!entry.isInUse)
		{
			entry.isInUse = true;
			return entry.cachedTexture;
		}
	}

	// Resource, not wgpu::Texture: binding it to the bare handle would run
	// the implicit conversion and drop the id before it is ever stored.
	const Resource<wgpu::Texture> texture =
		device_.createTexture(wgpu::TextureDescriptor{
			.label = key.label,
			.usage = key.usage,
			.dimension = key.dimension,
			.size = {key.width, key.height, key.depthOrArrayLayers},
			.format = key.format,
			.mipLevelCount = key.mipLevels,
			.sampleCount = key.sampleCount,
		});

	const CachedTexture cachedTexture{
		.texture = texture,
		.view = Resource<wgpu::TextureView>{texture->CreateView()},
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
		std::erase_if(entries,
			[](const Entry& entry)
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
