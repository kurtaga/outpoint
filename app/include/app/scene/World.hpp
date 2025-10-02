#pragma once

#include "rrc/Registry.hpp"
#include "ecs/Scene.hpp"

#include "app/scene/EntityBuilder.hpp"
#include "app/scene/Components.hpp"
#include "app/scene/Systems.hpp"

namespace app
{
    class World
    {
    public:
        World(ecs::Scene& scene, rrc::Registry& rrc)
            : scene_(scene), rrc_(rrc)
        {
            ecs::Entity root = scene.root();
            auto rootWorldTransform = rrc.create<Transform, Trs>();
            scene.addComponent<LocalTransform>(root);
            scene.addComponent<WorldTransform>(root, rootWorldTransform);
        }

        EntityBuilder spawn(ecs::Entity parent = {})
        {
            return EntityBuilder{ scene_, rrc_, parent };
        }

        void update(float dt, const core::InputState& inputState, core::TaskScheduler& taskScheduler,
            renderer::Device& device, renderer::Allocator& allocator,
            renderer::FrameInput& frameInput)
        {
            transformSystem(scene_, rrc_);
            flyCameraControllerSystem(scene_, rrc_, inputState, dt);
            streamingSystem(scene_, rrc_, allocator, taskScheduler);
            //boundsBuildSystem(scene_, rrc_);
            //cullingSystem(scene_, rrc_);
            frameUploadSystem(scene_, rrc_, allocator, device);
            frameInputSystem(scene_, rrc_, frameInput);
        }

    private:
        ecs::Scene& scene_;
        rrc::Registry& rrc_;
    };
}