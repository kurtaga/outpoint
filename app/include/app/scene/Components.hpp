#pragma once

#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "rrc/Registry.hpp"

#include "app/resources/Resources.hpp"

namespace app
{
    struct LocalTransform
    {
        Trs trs;
        Matrix matrix; // cached matrix
        bool isDirty = true; // dirty on init
    };

    struct WorldTransform
    {
        rrc::ResourceHandle<Transform> resource;
    };

    template <typename T>
    struct Renderable
    {
        rrc::ResourceHandle<T> geometry;
        rrc::ResourceHandle<Transform> transform;
    };

    struct CameraParams
    {
        float fov = 45.0f; // 57.3f; // vertical fov (fovY)
        float nearPlane = 0.1f;
        float farPlane = 1000.0f;
        glm::vec2 viewport{ 0.0f };
        float aspectRatio = 1.0f;
    };

    // TODO: active camera a tag, another component for the camera resource
    struct ActiveCamera
    {
        rrc::ResourceHandle<Camera> resource;
    };

    struct FlyCameraController
    {
        // Tuning
        float speed = 17.0f;
        float sensitivity = 0.01f;

        // Orientation
        float yaw = 0.0f;
        float pitch = 0.0f;

        // Input state
        double lastPointerX = 0.0;
        double lastPointerY = 0.0;
        bool rotating = false;
    };
}