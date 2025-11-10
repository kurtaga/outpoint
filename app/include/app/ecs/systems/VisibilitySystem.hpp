#pragma once

#include "ecs/World.hpp"
#include "rrc/Registry.hpp"
#include "core/Frustum.hpp"

#include "app/ecs/Components.hpp"
#include "app/rrc/Representations.hpp"

namespace app
{
	class VisibilitySystem
	{
	public:
        VisibilitySystem(ecs::World& world, rrc::Registry& rrc)
			: world_(world), rrc_(rrc)
		{
		}

        void update(const app::CameraState& cameraState)
        {
            // Breadth-first traversal to respect spatial hierarchy
            // (early-out when parent culled)
            world_.traverseBfs(world_.root(),
                [&](ecs::Entity entity)
                {
                    // Only entities with bounding boxes are considered
                    if (!world_.hasComponent<WorldBbox>(entity) ||
                        !world_.hasComponent<Renderable<PointCloud>>(entity))
                    {
                        return true; // continue traversal
                    }

                    auto& worldBbox = world_.getComponent<WorldBbox>(entity);
                    auto& renderable = world_.getComponent<Renderable<PointCloud>>(entity);

                    CopcChunk& copcChunk = rrc_.get<CopcChunk>(renderable.geometry);

                    bool visible = testFrustum(cameraState, worldBbox)
                        && testLod(cameraState, worldBbox, copcChunk.spacing);

                    // Apply or remove the Visible tag
                    if (visible)
                    {
                        world_.addComponent<InFrustum>(entity);
                        world_.addComponent<InLod>(entity);
                    }
                    else
                    {
                        world_.removeComponent<InFrustum>(entity);
                        world_.removeComponent<InLod>(entity);
                    }

                    // If outside, skip its children entirely
                    return visible;
                }
            );
        }

        bool testFrustum(const app::CameraState& cameraState, WorldBbox& worldBbox)
        {
            core::Frustum frustum = core::Frustum::fromViewProjection(cameraState.viewProjection);

            core::FrustumTest result = frustum.test(worldBbox.bbox);

            return result != core::FrustumTest::Outside;
        }

        bool testLod(const app::CameraState& cameraState, WorldBbox& worldBbox, double spacing)
        {
            float dist = glm::distance(worldBbox.bbox.center(), cameraState.translation);
            float pixelSize = spacing / dist; // approximate projected size
            float projectedSize = pixelSize * cameraState.focal.y;

            return projectedSize > 1.0f; // or threshold per LOD level
        }

	private:
		ecs::World& world_;
        rrc::Registry& rrc_;
	};
}