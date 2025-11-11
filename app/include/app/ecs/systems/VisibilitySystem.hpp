#pragma once

#include <string>

#include "ecs/System.hpp"
#include "core/Frustum.hpp"

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"
#include "app/rrc/Representations.hpp"

namespace app
{
	class VisibilitySystem : public System
	{
	public:
        void run(ecs::Services& services, Context& context) override
        {
            auto& world = services.get<ecs::World>();
            auto& rrc = services.get<rrc::Registry>();

            // Breadth-first traversal to respect spatial hierarchy
            // (early-out when parent culled)
            world.traverseBfs(world.root(),
                [&](ecs::Entity entity)
                {
                    // Only entities with bounding boxes are considered
                    if (!world.hasComponent<WorldBbox>(entity) ||
                        !world.hasComponent<Renderable<PointCloud>>(entity))
                    {
                        return true; // continue traversal
                    }

                    auto& worldBbox = world.getComponent<WorldBbox>(entity);
                    auto& renderable = world.getComponent<Renderable<PointCloud>>(entity);

                    CopcChunk& copcChunk = rrc.get<CopcChunk>(renderable.geometry);

                    bool visible = testFrustum(context.camera, worldBbox)
                        && testLod(context.camera, worldBbox, copcChunk.spacing);

                    // Apply or remove the Visible tag
                    if (visible)
                    {
                        world.addComponent<InFrustum>(entity);
                        world.addComponent<InLod>(entity);
                    }
                    else
                    {
                        world.removeComponent<InFrustum>(entity);
                        world.removeComponent<InLod>(entity);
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
       
        std::string name() override { return "Visibility system"; }
	};
}