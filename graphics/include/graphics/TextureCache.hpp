#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "core/Hash.hpp"
#include "graphics/Device.hpp"

namespace graphics
{

struct CachedTexture
{
	Resource<wgpu::Texture> texture;
	wgpu::TextureView view; // default view
	
	[[nodiscard]] std::uint64_t id() const { return texture.id(); }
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
	std::uint32_t width = 0;
	std::uint32_t height = 0;
	std::uint32_t depthOrArrayLayers = 0;
	wgpu::TextureFormat format = wgpu::TextureFormat::Undefined;
	std::uint32_t mipLevels = 1;
	std::uint32_t sampleCount = 1;

	// TODO: instead of storing std::size_t in caches use the key directly,
	// to avoid/resolve hash collisions, when two hashes map to the same
	// std::size_t.
	// This also has to be done in PipelineCache.
	bool operator==(const TextureKey& key) const = default;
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

namespace graphics
{

class TextureCache
{
public:
	// TODO: Device is passed in ctor in caches and on call sites in buffers.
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
		// std::uint32_t framesUnused = 0;
	};

	Device& device_;
	// std::size_t nextId_ = 1;
	// std::uint64_t collapses to std::size_t (which could be 32-bit
	// on some targets, like WASM) in std::unordered_map.
	// But it doesn't matter, since TextureKey has operator== defined
	// that resolves hash collisions anyway.
	std::unordered_map<TextureKey, std::vector<Entry>,
		core::Hasher<TextureKey>> map_;
};

} // namespace graphics