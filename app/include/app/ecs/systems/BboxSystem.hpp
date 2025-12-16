#pragma once

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"

namespace app
{
	class BboxSystem : public System
	{
	public:
		void run(ecs::Services& services, Context& context) override
		{
			auto& world = services.get<ecs::World>();

			world.forEach<LocalBbox, WorldBbox, WorldTransform, DirtyBbox>(
				[&](ecs::Entity entity, LocalBbox& localBbox, WorldBbox& worldBbox,
					WorldTransform& worldTransform)
				{
					worldBbox.bbox = localBbox.bbox;
				
					const Matrix4& worldMatrix = worldTransform.matrix;
					worldBbox.bbox.transform(worldMatrix.data);

					world.removeComponent<DirtyBbox>(entity);
				}
			);
		}

		std::string name() override { return "Bbox system"; }
	};
}