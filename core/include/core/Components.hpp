#pragma once

#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "rrc/Resource.hpp"
#include "rc/Transform.hpp"

namespace core
{

    struct Hierarchy
    {
		entt::entity parent{ entt::null };
		std::vector<entt::entity> children{}; // TODO: optimize to first child + next sibling (no heap allocation)
    };

    struct WorldTransform
    {
        glm::mat4 worldMatrix{ 1.0f }; // cache
    };

    // TODO: dependency
    struct Transform
    {
        rrc::TypedHandle<rrc::Transform> resource;

        //glm::vec3 position{ 0.0f };
        //glm::quat rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
        //glm::vec3 scale{ 1.0f };

        //glm::mat4 worldMatrix{ 1.0f }; // cache

        //// Position only
        //explicit Transform(const glm::vec3& position_)
        //    : position(position_)
        //{
        //}

        //// Position + rotation
        //Transform(const glm::vec3& position_, const glm::quat& rotation_)
        //    : position(position_), rotation(rotation_)
        //{
        //}

        //// Position + rotation + scale
        //Transform(const glm::vec3& position_, const glm::quat& rotation_, const glm::vec3& scale_)
        //    : position(position_), rotation(rotation_), scale(scale_)
        //{
        //}

        //// Optional: cache the local/world matrix for efficiency
        //glm::mat4 localMatrix() const
        //{
        //    glm::mat4 T = glm::translate(glm::mat4(1.0f), position);
        //    glm::mat4 R = glm::mat4_cast(rotation);
        //    glm::mat4 S = glm::scale(glm::mat4(1.0f), scale);

        //    return T * R * S;
        //}
    };

    struct Camera
    {
        float fov = 57.3f;
        float nearPlane = 0.1f;
        float farPlane = 1000.0f;
        float aspectRatio = 1.0f;

        glm::mat4 view{ 1.0f };
        glm::mat4 proj{ 1.0f };
        glm::mat4 viewProj{ 1.0f };

        glm::vec2 viewport{ 0.0f };  // width, height
        glm::vec2 focal{ 0.0f };     // fx, fy
        glm::vec3 position{ 0.0f };

        Camera(float fov_, float near_, float far_, glm::vec2 vp, float aspect)
            : fov(fov_), nearPlane(near_), farPlane(far_), aspectRatio(aspect), viewport(vp)
        {
        }
    };

    struct ActiveCamera
    {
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
		uint32_t transformIndex = 0; // index into a transform buffer
    };

    struct PointCloud
    {
        rrc::TypedHandle<rrc::PointCloud> resource;
    };

    struct GaussianSplat
    {
        rrc::TypedHandle<rrc::GaussianSplat> resource;
    };
}