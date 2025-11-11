#pragma once

#include "ecs/System.hpp"

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"
#include "app/rrc/Converters.hpp"

namespace app
{
	class TransformSystem : public System
	{
	public:
		void run(ecs::Services& services, Context& context) override
		{
			auto& world = services.get<ecs::World>();

			world.forEach<DirtyTransform, LocalTransform, WorldTransform>(
				[&](ecs::Entity dirtyRootEntity, LocalTransform& localTransform,
					WorldTransform& worldTransform)
				{
					Matrix parentMatrix = Matrix::identity();

					if (world.hasComponent<ecs::Parent>(dirtyRootEntity))
					{
						ecs::Entity parent = world.getComponent<ecs::Parent>(dirtyRootEntity).entity;
						if (world.hasComponent<WorldTransform>(parent))
						{
							parentMatrix = world.getComponent<WorldTransform>(parent).matrix;
						}
					}

					updateDirtySubTree(world, dirtyRootEntity, parentMatrix);
				}
			);
		}

		// TODO: recursion is not cache friendly, flatten it
		void updateDirtySubTree(ecs::World& world, ecs::Entity& entity,
			const Matrix& parentMatrix)
		{
			LocalTransform& localTransform = world.getComponent<LocalTransform>(entity);
			WorldTransform& worldTransform = world.getComponent<WorldTransform>(entity);

			Matrix localMatrix;
			convert(localTransform.trs, localMatrix);

			worldTransform.matrix = parentMatrix * localMatrix;

			world.removeComponent<DirtyTransform>(entity);

			if (world.hasComponent<ecs::Children>(entity))
			{
				ecs::Children& children = world.getComponent<ecs::Children>(entity);
				for (ecs::Entity child : children.entities)
				{
					updateDirtySubTree(world, child, worldTransform.matrix);
				}
			}
		}

		std::string name() override { return "Transform system"; }
	};
}