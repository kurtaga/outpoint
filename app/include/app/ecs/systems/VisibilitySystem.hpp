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
            auto& settings = services.get<Settings>();
            auto& world = services.get<ecs::World>();
            auto& rrc = services.get<rrc::Registry>();
            auto& copc = services.get<core::Copc>();

            size_t totalPointCount = 0; // current frame point count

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

                    bool visible = false;
                    size_t pointCount = 0;

                    if (rrc.has<CopcChunk>(renderable.resource))
                    {
                        CopcChunk& copcChunk = rrc.get<CopcChunk>(renderable.resource);

                        visible = testFrustum(context.camera, worldBbox)
                            && testLod(context.camera, worldBbox, copcChunk.spacing);

                        core::CopcEntry& entry = copc.tileset(copcChunk.tilesetId).entry(copcChunk.key);
                        pointCount = entry.pointCount;

                    } else if (rrc.has<File<Las>>(renderable.resource))
                    {
                        visible = testFrustum(context.camera, worldBbox);

                        pointCount = 0;

					}
                    else
                    {
                        visible = false;
                    }

                    /*if (totalPointCount + pointCount > settings.maxPointCount)
                    {
                        world.removeComponent<InFrustum>(entity);
                        world.removeComponent<InLod>(entity);

                        return false;
                    }*/

                    totalPointCount += pointCount;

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

        bool testFrustum(const app::CameraUniform& cameraState, WorldBbox& worldBbox)
        {
            core::Frustum frustum = core::Frustum::fromViewProjection(cameraState.viewProjection);

            core::FrustumTest result = frustum.test(worldBbox.bbox);

            return result != core::FrustumTest::Outside;
        }

        bool testLod(const app::CameraUniform& cameraState, WorldBbox& worldBbox, double spacing)
        {
            float dist = glm::distance(worldBbox.bbox.center(), cameraState.position);
            float pixelSize = spacing / dist; // approximate projected size
            float projectedSize = pixelSize * cameraState.focalLength.y;

            return projectedSize > 2.0f; // or threshold per LOD level
        }
       
        std::string name() override { return "Visibility system"; }
	};
}