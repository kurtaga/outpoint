#pragma once

#include <bitset>

namespace engine
{

static constexpr size_t MAX_RENDER_LAYERS = 32;

struct RenderLayers
{
	std::bitset<MAX_RENDER_LAYERS> mask{ 1 }; // layer 0 by default

	RenderLayers() = default;

	RenderLayers(std::initializer_list<size_t> layers)
		: mask(0)
	{
		for (auto i : layers)
		{
			mask.set(i);
		}
	}

	RenderLayers with(size_t index) const
	{
		RenderLayers layers = *this;

		layers.mask.set(index);

		return layers;
	}

	bool anyOf(const RenderLayers& other) const
	{
		return (mask & other.mask).any();
	}

	bool operator==(const RenderLayers& other) const = default;
};

} // namespace engine