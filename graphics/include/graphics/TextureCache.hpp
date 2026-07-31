#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <functional>

#include <webgpu/webgpu_cpp.h>

#include "core/Hash.hpp"
#include "graphics/Device.hpp"

namespace graphics
{

struct CachedTexture
{
	// Invalid CachedTexture has id 0.
	size_t id = 0;
	wgpu::Texture texture;
	wgpu::TextureView view; // default view
};

struct TextureKey
{
	// NOTE: label is in the key on purpose, so that distinct labels
	// mean distinct textures. Hashing the label helps discriminate
	// otherwise-identical textures (e.g. a ping-pong pair).
	// This is important so that the same CachedTexture.id represents the same
	// wgpu::TextureView, which for example allows bind groups to check
	// whether id changed to recreate.
	std::string_view label;
	wgpu::TextureUsage usage = wgpu::TextureUsage::None;
	wgpu::TextureDimension dimension = wgpu::TextureDimension::e2D;
	uint32_t width = 0;
	uint32_t height = 0;
	uint32_t depthOrArrayLayers = 0;
	wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
	uint32_t mipLevels = 1;
	uint32_t sampleCount = 1;

	// TODO: instead of storing size_t in caches use the key directly,
	// to avoid/resolve hash collisions, when two hashes map to the same
	// size_t.
	// This also has to be done in PipelineCache.
	// bool operator==(const TextureKey&) const = default;
};

class TextureCache
{
public:
	// TODO: you pass Device in ctor in caches
	// and on call sites in buffers.
	// It is true storing a reference makes the class non-move-assignable,
	// which is problematic for storing it as components.
	// However this needs more attention and be more standardized
	// across graphics module.
	TextureCache(Device& device)
		: device_(device)
	{
	}

	CachedTexture acquire(TextureKey key);

	// Call at end of a frame.
	void sweep();

private:
	struct Entry
	{
		CachedTexture cachedTexture;
		bool isInUse = false;
		// TODO: possibly keep alive for a few frames.
		// uint32_t framesUnused = 0;
	};

	Device& device_;
	size_t nextId_ = 1;
	std::unordered_map<std::uint64_t, std::vector<Entry>> map_;

};

} // namespace graphics

namespace core
{

template<>
struct Hasher<graphics::TextureKey>
{
	std::uint64_t operator()(const graphics::TextureKey& key) const;
};

} // namespace core