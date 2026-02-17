#pragma once

#include <cstdint>
#include <bitset>
#include <cassert>
#include <span>

namespace engine
{

static constexpr uint32_t MAX_RENDER_LAYERS = 16;

// TODO: std::bitset is not ideal for constexpr.
// We could however make this class methods constexpr by 
// using unsigned integers directly.
struct RenderLayers
{
	// std::bitset default constructor initializes all bits to zero.
	// So default construction means no layers visible - same as none().
	std::bitset<MAX_RENDER_LAYERS> mask{};


	// Default "see all" is that all bits are set to 1.
	static RenderLayers all()
	{
		RenderLayers layers;

		layers.mask.set();

		return layers;
	}

	static RenderLayers none()
	{
		RenderLayers layers;

		layers.mask.reset();

		return layers;
	}

	static RenderLayers fromLayer(uint32_t number)
	{
		assert(number < MAX_RENDER_LAYERS && "Max render layers exceeded");

		RenderLayers layers;

		layers.mask.set(number);

		return layers;
	}

	static RenderLayers fromLayers(std::span<const uint32_t> numbers)
	{
		RenderLayers layers;

		for (uint32_t number : numbers)
		{
			assert(number < MAX_RENDER_LAYERS && "Max render layers exceeded");

			layers.mask.set(number);
		}

		return layers;
	}

	RenderLayers with(uint32_t number) const
	{
		assert(number < MAX_RENDER_LAYERS && "Max render layers exceeded");

		RenderLayers result = *this;

		result.mask.set(number);

		return result;
	}

	RenderLayers without(uint32_t number) const
	{
		assert(number < MAX_RENDER_LAYERS && "Max render layers exceeded");

		RenderLayers result = *this;

		result.mask.reset(number);

		return result;
	}

	// Do we share any layer?
	bool sharesAny(RenderLayers other) const
	{
		return (mask & other.mask).any();
	}

	// Do we share all layers?
	bool sharesAll(RenderLayers other) const
	{
		return (mask & other.mask) == other.mask;
	}
};

} // namespace engine