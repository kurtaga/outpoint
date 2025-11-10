#pragma once

#include "ecs/System.hpp"
#include "ecs/World.hpp"

#include "app/ecs/Components.hpp"

namespace app
{
	class BboxSystem : public ecs::System<SystemState>
	{
	public:
		void run(SystemState& state) override
		{
			state.world.forEach<LocalBbox, WorldBbox, WorldTransform, DirtyBbox>(
				[&](ecs::Entity entity, LocalBbox& localBbox, WorldBbox& worldBbox,
					WorldTransform& worldTransform)
				{
					worldBbox.bbox = localBbox.bbox;
				
					const Matrix& worldMatrix = worldTransform.matrix;
					worldBbox.bbox.transform(worldMatrix.data);

					state.world.removeComponent<DirtyBbox>(entity);
				}
			);
		}

		std::string name() override { return "BboxSystem"; }
	};
}