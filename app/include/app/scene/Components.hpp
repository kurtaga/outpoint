#pragma once

#include <vector>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "rrc/Registry.hpp"
#include "core/AABB.hpp"

#include "app/rrc/Resources.hpp"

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

    struct LocalBbox
    {
        core::AABB bbox;
    };

    struct WorldBbox
    {
        core::AABB bbox;
    };

    struct Culled
    {
    };

    // TODO: also no unloading - we only need overwriting?
    enum class StreamTarget : uint32_t
    {
        None = 0,
        Disk = 1 << 0, // TODO: Remote
        Cpu = 1 << 1,
        Gpu = 1 << 2
    };

    enum class StreamStatus
    {
        Idle, // not doing anything
        Streaming, // reading from disk or uploading to gpu
        Ready, // target reached
        Failed // error state
    };

    inline StreamTarget operator|(StreamTarget a, StreamTarget b)
    {
        return static_cast<StreamTarget>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
    }

    inline bool has(StreamTarget value, StreamTarget flag)
    {
        return (static_cast<uint32_t>(value) & static_cast<uint32_t>(flag)) != 0;
    }

    struct Streamable
    {
        StreamTarget target = StreamTarget::None;
        StreamStatus status = StreamStatus::Idle;
    };

    template <typename T>
    struct Renderable
    {
        rrc::ResourceHandle<T> geometry;
        rrc::ResourceHandle<Transform> transform;
    };

    struct CameraParams
    {
        float fov = 90.0f; // vertical fov (fovY)
        float nearPlane = 0.1f;
        float farPlane = 1000.0f;
        glm::vec2 viewport{ 0.0f };
        float aspectRatio = 1.0f;
    };

    // TODO: active camera as a tag, another component for the camera resource
    struct ActiveCamera
    {
        rrc::ResourceHandle<Camera> resource;
    };

    struct FlyCameraController
    {
        // Tuning
        float speed = 57.0f;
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