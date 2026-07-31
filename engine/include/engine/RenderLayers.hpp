#pragma once

#include <cstddef>
#include <initializer_list>
#include <bitset>

namespace engine
{

static constexpr std::size_t MAX_RENDER_LAYERS = 32;

struct RenderLayers
{
	std::bitset<MAX_RENDER_LAYERS> mask{ 1 }; // layer 0 by default

	RenderLayers() = default;

	RenderLayers(std::initializer_list<std::size_t> layers);

	RenderLayers with(std::size_t index) const;

	bool anyOf(const RenderLayers& other) const;

	bool operator==(const RenderLayers& other) const = default;
};

} // namespace engine