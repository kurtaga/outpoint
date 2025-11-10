#pragma once

#include "ecs/World.hpp"

#include "app/ecs/Components.hpp"

namespace app
{
	class StreamTargetSystem
	{
	public:
		StreamTargetSystem(ecs::World& world)
			: world_(world)
		{
		}

		void update()
		{
			world_.forEach<Renderable<PointCloud>, Streamable, InFrustum, InLod>(
				[&](ecs::Entity entity, Renderable<PointCloud>& renderable,
					Streamable& streamable)
				{
					streamable.target |= StreamTarget::Cpu;
					streamable.target |= StreamTarget::Gpu;
				}
			);
		}

	private:
		ecs::World& world_;
	};
}