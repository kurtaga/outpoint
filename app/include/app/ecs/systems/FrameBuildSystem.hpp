#pragma once

#include <glm/glm.hpp>

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"

namespace app
{
    class FrameBuildSystem : public System
    {
    public:

        void run(ecs::Services& services, Context& context) override
        {
            auto& settings = services.get<Settings>();
            auto& world = services.get<ecs::World>();
            auto& rrc = services.get<rrc::Registry>();
            auto& allocator = services.get<renderer::Allocator>();
            auto& vramCache = services.get<renderer::VramCache>();

            // Cameras
            world.forEach<ActiveCamera>(
                [&](ecs::Entity entity, ActiveCamera& activeCamera)
                {
                    rrc.convert<CameraUniform, Buffer<Uniform>>(activeCamera.resource, allocator);
                    context.frameInput.camera = &rrc.get<Buffer<Uniform>>(activeCamera.resource);
                }
            );

            world.forEach<Renderable<PointCloud>, WorldTransform, InFrustum, InLod>(
                [&](ecs::Entity entity, Renderable<PointCloud>& renderable, WorldTransform& worldTransform)
                {
                    //if (world.hasComponent<Culled>(entity))
                    //{
                    //    return; // skip completely
                    //}

                    rrc.get<Matrix>(renderable.transform) = worldTransform.matrix;

                    if (!rrc.has<Buffer<Storage>>(renderable.transform))
                    {
                        rrc.convert<Matrix, Buffer<Storage>>(renderable.transform, allocator);
                    }
                    rrc.convert<Matrix, Buffer<Storage>>(renderable.transform, allocator);


                    if (rrc.has<VramArray<Vertex>>(renderable.geometry))
                    {
                        VramArray<Vertex>& vramArray = rrc.get<VramArray<Vertex>>(renderable.geometry);

                        auto segmentOpt = vramCache.resolve(vramArray.vramId);

                        if (!segmentOpt)
                        {
                            return;
                        }

                        renderer::VramSegment* segment = *segmentOpt;
                        context.frameInput.items.push_back(FrameItem{
                            segment,
                            vramArray.count,
                            renderable.spacing,
                            rrc.get<Buffer<Storage>>(renderable.transform)
                            });

                    }

                    world.removeComponent<InFrustum>(entity);
                    world.removeComponent<InLod>(entity);
                }
            );
        }
        
        std::string name() override { return "Frame build system"; }
    };
}