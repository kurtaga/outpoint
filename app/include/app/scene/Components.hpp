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
        Matrix matrix; // cached matrix
        bool isDirty = true; // dirty on init
    };

    struct WorldTransform
    {
        rrc::ResourceHandle<Transform> resource;
        //bool isDirty = true;
    };

    struct LocalBbox
    {
        core::AABB bbox;
    };

    struct WorldBbox
    {
        core::AABB bbox;
    };

  //  struct CopcSource
  //  {
  //      std::filesystem::path path;
		//bool initialized = false;
  //  };

    //struct CopcUnloaded
    //{
    //    core::CopcPageHandle page;
    //};

  /*  struct CopcTileChunk
    {
        core::CopcTile tile;
        rrc::ResourceHandle<PointCloud> data;
    };

    struct CopcTilePage
    {
        core::CopcTile tile;
    };*/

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
        Idle, // not doing anything, but should start streaming
        Streaming, // reading from disk or uploading to gpu
        Ready, // target reached
        Failed // error state
    };

    inline StreamTarget operator|(StreamTarget a, StreamTarget b)
    {
        return static_cast<StreamTarget>(static_cast<uint32_t>(a) | static_cast<uint32_t>(b));
    }

    inline StreamTarget operator&(StreamTarget a, StreamTarget b)
    {
        return static_cast<StreamTarget>(
            static_cast<uint32_t>(a) & static_cast<uint32_t>(b)
            );
    }

    inline StreamTarget operator~(StreamTarget a)
    {
        return static_cast<StreamTarget>(
            ~static_cast<uint32_t>(a)
            );
    }

    inline StreamTarget& operator|=(StreamTarget& a, StreamTarget b)
    {
        a = a | b;
        return a;
    }

    inline StreamTarget& operator&=(StreamTarget& a, StreamTarget b)
    {
        a = a & b;
        return a;
    }


    inline bool has_target(StreamTarget value, StreamTarget flag)
    {
        return (static_cast<uint32_t>(value) & static_cast<uint32_t>(flag)) != 0;
    }

    struct Streamable
    {
        StreamTarget target = StreamTarget::None;
        StreamTarget current = StreamTarget::Disk;
        StreamStatus status = StreamStatus::Idle;

        bool shouldStreamIn(StreamTarget queryTarget) const noexcept
        {
            return has_target(target, queryTarget) && !has_target(current, queryTarget);
        }

        bool shouldStreamOut(StreamTarget queryTarget) const noexcept
        {
            return !has_target(target, queryTarget) && has_target(current, queryTarget);
        }

        bool isIdle() const noexcept
        {
            return status == StreamStatus::Idle;
        }

        bool isStreaming() const noexcept
        {
            return status == StreamStatus::Streaming;
		}

        bool isReady() const noexcept
        {
            return status == StreamStatus::Ready;
        }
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

    struct RtsCameraController
    {
        // Mouse sensitivities
        float panSensitivity = 0.045f;    // world units per pixel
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
        float maxPitch = glm::radians(-15.0f);
        float minDistance = 2.0f;
        float maxDistance = 1500.0f;

        // Internal state...
        glm::vec3 target = glm::vec3(0);
        glm::vec3 panVelocity = glm::vec3(0);
        glm::vec2 orbitVelocity = glm::vec2(0);
        float zoomVelocity = 0.0f;

        float yaw = 0.0f;
        float pitch = glm::radians(-45.0f);
        float distance = 1500.0f;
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
}