#include "core/Camera.hpp"

#include <iostream>
#include <cstdint>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

namespace core
{
    Camera::Camera(uint32_t width, uint32_t height, float fov, float nearPlane, float farPlane,
        glm::vec3 target, float targetDistance, float yaw, float pitch)
        : m_width(width), m_height(height),
        m_fov(fov), m_nearPlane(nearPlane), m_farPlane(farPlane),
        m_target(target), m_targetDistance(targetDistance),
        m_worldUp(0.0f, 1.0f, 0.0f), m_worldRight(1.0f, 0.0f, 0.0f)
    {
        resize(width, height);
        setQuaternionFromEuler(yaw, pitch);
        update();
    }

    void Camera::setQuaternionFromEuler(float yaw, float pitch)
    {
        float yawRad = glm::radians(yaw);
        float pitchRad = glm::radians(pitch);

        glm::quat qYaw = glm::angleAxis(yawRad, m_worldUp);
        glm::vec3 rightAfterYaw = glm::normalize(qYaw * m_worldRight);
        glm::quat qPitch = glm::angleAxis(pitchRad, rightAfterYaw);

        // Order matters, first yaw, then pitch
        m_quaternion = glm::normalize(qPitch * qYaw);
    }

    // Recalculates aspect ratio
    void Camera::resize(uint32_t width, uint32_t height)
    {
        if (height == 0)
        {
            m_aspectRatio = 1.0f;
        }
        else
        {
            m_aspectRatio = static_cast<float>(width) / static_cast<float>(height);
        }

        m_width = width;
        m_height = height;

        m_projectionMatrix = glm::perspective(glm::radians(m_fov), m_aspectRatio, m_nearPlane, m_farPlane);
    }

    void Camera::update()
    {
        glm::vec3 offset = glm::vec3(0.0f, 0.0f, m_targetDistance);  // along -Z in camera space
        offset = m_quaternion * offset; // rotate offset to world space
        m_position = m_target + offset;

        // Derive camera axes
        m_forward = m_quaternion * glm::vec3(0, 0, -1);
        m_up = m_quaternion * glm::vec3(0, 1, 0);
        m_right = m_quaternion * glm::vec3(1, 0, 0);
    }


    void Camera::setTargetDistance(float targetDistance)
    {
        m_targetDistance = glm::max(0.0f, targetDistance); // Prevent inverting the camera
    }

    std::pair<float, float> Camera::getFocal() const
    {
        float fy = (m_height / 2.0f) / tan(glm::radians(m_fov) / 2.0f);
        float fx = fy * m_aspectRatio;

        return { fx, fy };
    }

    glm::mat4 Camera::getViewMatrix() const
    {

        glm::mat4 viewMatrix(1.0f);

        viewMatrix[0][0] = m_right.x;
        viewMatrix[1][0] = m_right.y;
        viewMatrix[2][0] = m_right.z;
        viewMatrix[3][0] = -glm::dot(m_right, m_position);

        viewMatrix[0][1] = m_up.x;
        viewMatrix[1][1] = m_up.y;
        viewMatrix[2][1] = m_up.z;
        viewMatrix[3][1] = -glm::dot(m_up, m_position);

        viewMatrix[0][2] = -m_forward.x;
        viewMatrix[1][2] = -m_forward.y;
        viewMatrix[2][2] = -m_forward.z;
        viewMatrix[3][2] = glm::dot(m_forward, m_position);

        viewMatrix[0][3] = 0.0f;
        viewMatrix[1][3] = 0.0f;
        viewMatrix[2][3] = 0.0f;
        viewMatrix[3][3] = 1.0f;

        return viewMatrix;
    }

    //glm::mat4 Camera::getViewMatrix() const
    //{
    //    return glm::lookAt(m_position, m_target, m_up);
    //}

    glm::mat4 Camera::getInverseViewMatrix() const
    {
        glm::mat4 camToWorld(1.0f);
        camToWorld[0] = glm::vec4(m_right, 0.0f);
        camToWorld[1] = glm::vec4(m_up, 0.0f);
        camToWorld[2] = glm::vec4(-m_forward, 0.0f);  // camera looks -Z
        camToWorld[3] = glm::vec4(m_position, 1.0f);
        return camToWorld;
    }
}