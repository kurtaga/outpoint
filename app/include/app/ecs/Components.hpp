#pragma once

#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "rrc/Registry.hpp"
#include "core/AABB.hpp"
#include "core/CopcTileset.hpp"

#include "app/rrc/Representations.hpp"
#include "app/rrc/Resources.hpp"

namespace app
{
    // TODO: improve whole transform and bbox ECS logic (way too slow)
    struct LocalTransform
    {
        Trs trs;
    };

    struct WorldTransform
    {
        Matrix matrix;
        //bool isDirty = true;
    };

    // TODO: is a tag really faster than boolean value
    // as then archetypes change frequently - slow?
    struct DirtyTransform
    {
    };

    struct LocalBbox
    {
        core::AABB bbox;
    };

    struct WorldBbox
    {
        core::AABB bbox;
    };

    struct DirtyBbox
    {
    };

    struct InFrustum
    {
    };

    struct InLod
    {
    };

    enum class StreamResidency : uint8_t
    {
        None,
        Disk,
        Cpu,
        Gpu
    };

    enum class StreamStatus : uint8_t
    {
        Idle,
        Loading, // streaming in
        Evicting, // streaming out
        Failed
    };

    struct Streamable
    {
        StreamResidency residency = StreamResidency::None;
        StreamStatus status = StreamStatus::Idle;
    };

    template <typename T>
    struct Renderable
    {
        rrc::ResourceHandle<T> geometry;
        rrc::ResourceHandle<Transform> transform;
        float spacing = 1.0;
    };

    struct CameraParams
    {
        float fovY = 90.0f; // vertical fov (fovY)
        float nearPlane = 0.1f;
        float farPlane = 1000.0f;
        uint32_t width = 0;
        uint32_t height = 0;
        //float aspectRatio = 1.0f; // already implied from width/height
    };

    // TODO: active camera as a tag, another component for the camera resource
    struct ActiveCamera
    {
        rrc::ResourceHandle<Camera> resource;
    };

    struct RtsCameraController
    {
        // Mouse sensitivities
        float panSensitivity = 0.11f;    // world units per pixel
        float rotateSensitivity = 0.001f;   // radians per pixel
        float zoomSensitivity = 0.4f;     // zoom factor per scroll tick

        // Keyboard speeds
        float panSpeed = 0.3f;    // units/sec
        float orbitSpeed = 0.5f;    // radians/sec
        float zoomSpeed = 12.0f;   // units/sec

        // Damping factors
        float panDamping = 5.0f;
        float orbitDamping = 5.0f;
        float zoomDamping = 5.0f;

        // Orbit constraints
        float minPitch = glm::radians(-85.0f);
        float maxPitch = glm::radians(-10.0f);
        float minDistance = 1.0f;
        float maxDistance = 2000000.0f;

        // Internal state...
        glm::vec3 target = glm::vec3(0);
        glm::vec3 panVelocity = glm::vec3(0);
        glm::vec2 orbitVelocity = glm::vec2(0);
        float zoomVelocity = 0.0f;

        float yaw = 0.0f;
        float pitch = glm::radians(-45.0f);
        float distance = 2000;
        bool dragging = false;
        double lastPointerX = 0.0;
        double lastPointerY = 0.0;
    };

    struct FlyCameraController
    {
        // Tuning
        float speed = 1.0f;
        float sensitivity = 0.01f;

        // Orientation
        float yaw = 0.0f;
        float pitch = 0.0f;

        // Input state
        double lastPointerX = 0.0;
        double lastPointerY = 0.0;
        bool rotating = false;
    };

    struct Planet
    {
        glm::dvec3 center; // world-space center (double for precision)

        double radius; // ground radius (RE)
        double atmosphereRadius; // atmosphere radius (RA)
    };
}