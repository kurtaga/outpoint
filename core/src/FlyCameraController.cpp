//#include "core/FlyCameraController.hpp"
//
//namespace core
//{
//
//    FlyCameraController::FlyCameraController(float speed, float sensitivity)
//        : speed_(speed), sensitivity_(sensitivity)
//    {
//    }
//
//    // TODO: make proper fly camera, this is demo
//    void FlyCameraController::update(Camera& camera, const InputState& input, float deltaTime)
//    {
//        glm::vec3 position = camera.position();
//        glm::quat orientation = camera.orientation();
//
//        // Movement 
//        glm::vec3 forward = camera.forward();
//        glm::vec3 right = camera.right();
//        glm::vec3 up = camera.up();
//
//        if (input.isKeyPressed(Key::W))
//        {
//            position += forward * speed_ * deltaTime;
//        }
//        if (input.isKeyPressed(Key::S))
//        {
//            position -= forward * speed_ * deltaTime;
//        }
//        if (input.isKeyPressed(Key::A))
//        {
//            position -= right * speed_ * deltaTime;
//        }
//        if (input.isKeyPressed(Key::D))
//        {
//            position += right * speed_ * deltaTime;
//        }
//        if (input.isKeyPressed(Key::Space))
//        {
//            position += up * speed_ * deltaTime;
//        }
//        if (input.isKeyPressed(Key::Shift))
//        {
//            position -= up * speed_ * deltaTime;
//        }
//
//        // Pointer Look
//        auto [px, py] = input.pointerPosition();
//        if (input.isPointerButtonPressed(MouseButton::Left))
//        {
//            if (!rotating_)
//            {
//                // First frame of rotation, reset last pointer position
//                lastPointerX_ = px;
//                lastPointerY_ = py;
//                rotating_ = true;
//            }
//
//            float dx = static_cast<float>(px - lastPointerX_);
//            float dy = static_cast<float>(py - lastPointerY_);
//
//            // Rotation increments
//            glm::quat qYaw = glm::angleAxis(-dx * sensitivity_, camera.up());     // yaw around current up
//            glm::quat qPitch = glm::angleAxis(-dy * sensitivity_, camera.right());  // pitch around current right
//
//            // Apply relative to current orientation
//            orientation = glm::normalize(qYaw * qPitch * orientation);
//        } else 
//        {
//            rotating_ = false;
//        }
//
//        lastPointerX_ = px;
//        lastPointerY_ = py;
//
//        camera.position(position);
//        camera.orientation(orientation);
//        camera.update();
//    }
//}