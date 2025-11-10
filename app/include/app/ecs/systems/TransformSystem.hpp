#pragma once

#include "ecs/System.hpp"

#include "app/ecs/SystemState.hpp"
#include "app/ecs/Components.hpp"
#include "app/rrc/Converters.hpp"

namespace app
{
	class TransformSystem : public ecs::System<SystemState>
	{
	public:
		void run(SystemState& state) override
		{
			state.world.forEach<DirtyTransform, LocalTransform, WorldTransform>(
				[&](ecs::Entity dirtyRootEntity, LocalTransform& localTransform,
					WorldTransform& worldTransform)
				{
					Matrix parentMatrix = Matrix::identity();

					if (state.world.hasComponent<ecs::Parent>(dirtyRootEntity))
					{
						ecs::Entity parent = state.world.getComponent<ecs::Parent>(dirtyRootEntity).entity;
						if (state.world.hasComponent<WorldTransform>(parent))
						{
							parentMatrix = state.world.getComponent<WorldTransform>(parent).matrix;
						}
					}

					updateDirtySubTree(state, dirtyRootEntity, parentMatrix);
				}
			);
		}

		// TODO: recursion is not cache friendly, flatten it
		void updateDirtySubTree(SystemState& state, ecs::Entity& entity,
			const Matrix& parentMatrix)
		{
			LocalTransform& localTransform = state.world.getComponent<LocalTransform>(entity);
			WorldTransform& worldTransform = state.world.getComponent<WorldTransform>(entity);

			Matrix localMatrix;
			convert(localTransform.trs, localMatrix);

			worldTransform.matrix = parentMatrix * localMatrix;

			state.world.removeComponent<DirtyTransform>(entity);

			if (state.world.hasComponent<ecs::Children>(entity))
			{
				ecs::Children& children = state.world.getComponent<ecs::Children>(entity);
				for (ecs::Entity child : children.entities)
				{
					updateDirtySubTree(state, child, worldTransform.matrix);
				}
			}
		}

		std::string name() override { return "TransformSystem"; }
	};
}