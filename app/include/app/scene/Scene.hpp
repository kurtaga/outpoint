#pragma once

#include <string>

#include "core/AABB.hpp"
#include "app/rrc/Representations.hpp"

namespace app
{
    struct CameraObject
    {
        Trs trs;
        float fov;
        float near;
        float far;
    };

    enum class StorageType
    {
        Disk,
        Network
    };

    struct RenderableObject
    {
        std::string path;
        StorageType storageType;
        Trs trs;
        core::AABB bbox;
    };

    using SceneObject = std::variant<CameraObject, RenderableObject>;

    class Scene
    {
    public:
        Scene() = default;
        ~Scene() = default;
        
        void add(const SceneObject& object)
        {
            objects_.push_back(object);
        };

        // Getters
        const core::AABB& bbox() const { return bbox_; }
        const std::vector<SceneObject>& objects() const { return objects_; }

    private:
        std::vector<SceneObject> objects_;
        core::AABB bbox_;
    };
}