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

    struct CameraComponent
    {
        float fov = 57.3f;
        float nearPlane = 0.1f;
        float farPlane = 1000.0f;
        glm::vec2 viewport{ 0.0f };
        float aspectRatio = 1.0f;

        rrc::ResourceHandle<Camera> resource;
    };

    struct ActiveCamera
    {
        // Tag
    };

    struct FlyCameraController
    {
        float speed = 10.0f;

        float yaw = 0.0f;
        float pitch = 0.0f;

        double lastPointerX = 0.0;
        double lastPointerY = 0.0;

        float sensitivity = 0.01f;

        bool rotating = false;
    };

    template <typename T>
    struct Renderable
    {
        rrc::ResourceHandle<T> geometry;
        rrc::ResourceHandle<Transform> transform;
    };
}