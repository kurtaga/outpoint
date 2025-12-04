#pragma once

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"

namespace app
{
    class CameraControllerSystem : public System
    {
    public:
        void run(ecs::Services& services, Context& context) override
        {
            auto& world = services.get<ecs::World>();
            auto& inputState = services.get<core::InputState>();

            world.forEach<RtsCameraController, LocalTransform>(
                [&](ecs::Entity entity, RtsCameraController& controller,
                    LocalTransform& localTransform)
                {
                    auto [px, py] = inputState.pointerPosition();

                    // Handle Mouse Input
                    if (inputState.isPointerButtonPressed(core::MouseButton::Left) ||
                        inputState.isPointerButtonPressed(core::MouseButton::Right))
                    {
                        if (!controller.dragging)
                        {
                            controller.dragging = true;
                            controller.lastPointerX = px;
                            controller.lastPointerY = py;
                        }

                        float dx = static_cast<float>(px - controller.lastPointerX);
                        float dy = static_cast<float>(py - controller.lastPointerY);

                        controller.lastPointerX = px;
                        controller.lastPointerY = py;

                        // Mouse pan -> velocity in local x/z
                        if (inputState.isPointerButtonPressed(core::MouseButton::Left))
                        {
                            controller.panVelocity.x += -dx * controller.panSensitivity;
                            controller.panVelocity.z += dy * controller.panSensitivity;
                        }
                        else if (inputState.isPointerButtonPressed(core::MouseButton::Right))
                        {
                            // Mouse orbit -> angular velocity
                            controller.orbitVelocity.x += -dx * controller.rotateSensitivity;
                            controller.orbitVelocity.y += -dy * controller.rotateSensitivity;
                        }
                    }
                    else
                    {
                        controller.dragging = false;
                    }

                    // Handle Scroll Zoom
                    auto [scrollX, scrollY] = inputState.pointerScrollDelta();
                    if (scrollY != 0.0)
                    {
                        controller.zoomVelocity += -static_cast<float>(scrollY) * controller.zoomSensitivity;
                    }

                    // Handle Keyboard Input
                    glm::vec3 kbMove(0.0f);

                    if (inputState.isKeyPressed(core::Key::W))
                        kbMove.z += 1.0f;
                    if (inputState.isKeyPressed(core::Key::S))
                        kbMove.z -= 1.0f;
                    if (inputState.isKeyPressed(core::Key::A))
                        kbMove.x -= 1.0f;
                    if (inputState.isKeyPressed(core::Key::D))
                        kbMove.x += 1.0f;

                    if (glm::length(kbMove) > 0.0f)
                    {
                        // Scale by distance so far zoomed out moves faster
                        controller.panVelocity += glm::normalize(kbMove) * controller.panSpeed * controller.distance * (float) context.dt;
                    }

                    if (inputState.isKeyPressed(core::Key::Q))
                        controller.orbitVelocity.x += controller.orbitSpeed * context.dt;
                    if (inputState.isKeyPressed(core::Key::E))
                        controller.orbitVelocity.x -= controller.orbitSpeed * context.dt;
                    if (inputState.isKeyPressed(core::Key::R))
                        controller.zoomVelocity -= controller.zoomSpeed * context.dt;
                    if (inputState.isKeyPressed(core::Key::F))
                        controller.zoomVelocity += controller.zoomSpeed * context.dt;

                    // --- Apply Velocities with Damping ---
                    // Orbit
                    controller.yaw += controller.orbitVelocity.x;
                    controller.pitch += controller.orbitVelocity.y;
                    controller.pitch = glm::clamp(controller.pitch, controller.minPitch, controller.maxPitch);

                    controller.orbitVelocity *= std::exp(-controller.orbitDamping * context.dt);

                    // Zoom
                    controller.distance *= (1.0f + controller.zoomVelocity * context.dt);
                    controller.distance = glm::clamp(controller.distance, controller.minDistance, controller.maxDistance);

                    controller.zoomVelocity *= std::exp(-controller.zoomDamping * context.dt);

                    // Pan
                    if (glm::length(controller.panVelocity) > 0.0001f)
                    {
                        // only yaw for ground plane panning
                        glm::quat yawRot = glm::angleAxis(controller.yaw, glm::vec3(0, 1, 0));
                        glm::vec3 forward = yawRot * glm::vec3(0, 0, -1);
                        glm::vec3 right = yawRot * glm::vec3(1, 0, 0);

                        forward.y = 0.0f;
                        right.y = 0.0f;
                        forward = glm::normalize(forward);
                        right = glm::normalize(right);

                        controller.target += right * controller.panVelocity.x;
                        controller.target += forward * controller.panVelocity.z;

                        controller.panVelocity *= std::exp(-controller.panDamping * context.dt);
                    }

                    // --- Compute Camera Transform ---
                    glm::quat yawRot = glm::angleAxis(controller.yaw, glm::vec3(0, 1, 0));
                    glm::quat pitchRot = glm::angleAxis(controller.pitch, glm::vec3(1, 0, 0));
                    glm::quat rot = yawRot * pitchRot;

                    glm::vec3 offset = rot * glm::vec3(0, 0, controller.distance);
                    glm::vec3 camPos = controller.target + offset;

                    localTransform.trs.translation = camPos;
                    localTransform.trs.rotation = glm::quatLookAt(
                        glm::normalize(controller.target - camPos),
                        glm::vec3(0, 1, 0)
                    );

                    world.addComponent<DirtyTransform>(entity);
                }
            );
        }

        std::string name() override { return "Camera controller system"; }
    };
}