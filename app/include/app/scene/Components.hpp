#pragma once

#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "rrc/Registry.hpp"

#include "app/resources/Transform.hpp"
#include "app/resources/Camera.hpp"
#include "app/resources/PointCloud.hpp"
#include "app/resources/GaussianSplat.hpp"

namespace app
{
    struct Hierarchy
    {
        ecs::Entity parent{ };
        std::vector<ecs::Entity> children{};
    };

    struct WorldTransform
    {
        glm::mat4 worldMatrix{ 1.0f }; // cache
    };

    struct TransformComponent
    {
        rrc::ResourceHandle<Transform> local;
        rrc::ResourceHandle<Transform> global;

        // TODO: hierarchy dependency?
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
        bool value = true; // TODO: tags need to have a value otherwise they are treated as void - forEach fails
    };

    struct FlyCameraController
    {
        float speed = 10.0f;
        float sensitivity = 0.01f;
        float yaw = 0.0f;
        float pitch = 0.0f;

        double lastPointerX = 0.0;
        double lastPointerY = 0.0;
        bool rotating = false;
    };

    struct Renderable
    {
        rrc::ResourceHandle<void> resource;
    };

    struct PointCloudComp
    {
        rrc::ResourceHandle<PointCloud> resource;
    };

    struct GaussianSplatComp
    {
        rrc::ResourceHandle<GaussianSplat> resource;
    };
}