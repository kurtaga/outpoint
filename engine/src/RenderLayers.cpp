#include "engine/RenderLayers.hpp"

#include "core/Assert.hpp"

namespace engine
{

RenderLayers::RenderLayers(std::initializer_list<std::size_t> layers)
		: mask(0)
	{
		for (auto i : layers)
		{
			OP_CHECK(i < MAX_RENDER_LAYERS &&
				"Render layer index exceeded max");

			mask.set(i);
		}
	}

RenderLayers RenderLayers::with(std::size_t index) const
{
	OP_CHECK(index < MAX_RENDER_LAYERS &&
		"Render layer index exceeded max");

	RenderLayers layers = *this;

	layers.mask.set(index);

	return layers;
}

bool RenderLayers::anyOf(const RenderLayers& other) const
{
	return (mask & other.mask).any();
}

} // namespace engine