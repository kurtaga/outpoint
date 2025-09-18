//#include "core/Camera.hpp"
//
//#include <iostream>
//#include <cstdint>
//
//#include <glm/glm.hpp>
//#include <glm/gtc/matrix_transform.hpp>
//
//namespace core
//{
//    Camera::Camera(uint32_t width, uint32_t height, float fov, float nearPlane, float farPlane,
//        glm::vec3 position, glm::quat orientation)
//        : width_(width), height_(height), fov_(fov), nearPlane_(nearPlane), farPlane_(farPlane),
//        position_(position), orientation_(orientation)
//    {
//        resize(width, height);
//        update();
//    }
//
//    void Camera::resize(uint32_t width, uint32_t height)
//    {
//        width_ = width;
//        height_ = height;
//
//        aspectRatio_ = (height > 0) ? float(width) / float(height) : 1.0f;
//
//        projectionMatrix_ = glm::perspectiveRH_ZO(glm::radians(fov_), aspectRatio_, nearPlane_, farPlane_);
//    }
//
//    void Camera::update()
//    {
//        // Recalculate basis vectors
//        forward_ = glm::normalize(orientation_ * glm::vec3(0, 0, -1));
//        up_ = glm::normalize(orientation_ * glm::vec3(0, 1, 0));
//        right_ = glm::normalize(glm::cross(forward_, up_)); // ensure orthogonal
//    }
//
//    // Places the camera at the origin (0, 0, 0). Transforms world point into camera space.
//    // It is the inverse of origin to camera matrix, so it is camera to origin
//    // Basically camera's inverse transform
//    glm::mat4 Camera::viewMatrix() const
//    {
//        // Standard FPS/free-fly style view matrix
//        return glm::lookAt(position_, position_ + forward_, up_);
//        //glm::mat4 rot = glm::mat4_cast(glm::conjugate(orientation_));
//        //glm::mat4 trans = glm::translate(glm::mat4(1.0f), -position_);
//        //return rot * trans;
//    }
//
//    // Places the camera at its world posiition
//    // Camera's transform
//    glm::mat4 Camera::inverseViewMatrix() const
//    {
//        glm::mat4 camToWorld{ 1.0f };
//
//        camToWorld[0] = glm::vec4(right_, 0.0f);
//        camToWorld[1] = glm::vec4(up_, 0.0f);
//        camToWorld[2] = glm::vec4(-forward_, 0.0f);
//        camToWorld[3] = glm::vec4(position_, 1.0f);
//
//        return camToWorld;
//    }
//
//
//    std::pair<float, float> Camera::focal() const
//    {
//        float fy = (height_ / 2.0f) / tan(glm::radians(fov_) / 2.0f);
//        float fx = fy * aspectRatio_;
//
//        return { fx, fy };
//    }
//
//}