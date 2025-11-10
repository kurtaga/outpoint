#pragma once

#include <glm/glm.hpp>

#include "ecs/World.hpp"
#include "rrc/Registry.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/VramCache.hpp"

#include "app/renderer/Render.hpp"
#include "app/ecs/Components.hpp"

namespace app
{
    class FrameBuildSystem
    {
    public:
        FrameBuildSystem(ecs::World& world, rrc::Registry& rrc,
            renderer::Allocator& allocator, renderer::VramCache& vramCache)
            : world_(world), rrc_(rrc), allocator_(allocator),
            vramCache_(vramCache)
        {
        }

        void update(renderer::FrameInput& frameInput)
        {
            // Cameras
            world_.forEach<ActiveCamera>(
                [&](ecs::Entity entity, ActiveCamera& activeCamera)
                {
                    rrc_.convert<CameraState, Buffer<Uniform>>(activeCamera.resource, allocator_);
                    frameInput.camera = rrc_.get<Buffer<Uniform>>(activeCamera.resource);
                }
            );


            world_.forEach<Renderable<PointCloud>, WorldTransform, InFrustum, InLod>(
                [&](ecs::Entity entity, Renderable<PointCloud>& renderable, WorldTransform& worldTransform)
                {
                    //if (world.hasComponent<Culled>(entity))
                    //{
                    //    return; // skip completely
                    //}

                    rrc_.get<Matrix>(renderable.transform) = worldTransform.matrix;

                    if (!rrc_.has<Buffer<Storage>>(renderable.transform))
                    {
                        rrc_.convert<Matrix, Buffer<Storage>>(renderable.transform, allocator_);
                    }
                    rrc_.convert<Matrix, Buffer<Storage>>(renderable.transform, allocator_);


                    if (rrc_.has<VramArray<Vertex>>(renderable.geometry))
                    {
                        VramArray<Vertex>& vramArray = rrc_.get<VramArray<Vertex>>(renderable.geometry);

                        auto segmentOpt = vramCache_.resolve(vramArray.vramId);

                        if (!segmentOpt)
                        {
                            return;
                        }

                        renderer::VramSegment* segment = *segmentOpt;
                        frameInput.items.push_back(FrameItem{
                            segment,
                            vramArray.count,
                            renderable.spacing,
                            rrc_.get<Buffer<Storage>>(renderable.transform)
                            });
                    }

                    world_.removeComponent<InFrustum>(entity);
                    world_.removeComponent<InLod>(entity);
                }
            );
        }

    private:
        ecs::World& world_;
        rrc::Registry& rrc_;
        renderer::Allocator& allocator_;
        renderer::VramCache& vramCache_;
    };
}