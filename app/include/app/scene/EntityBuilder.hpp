#pragma once

#include <filesystem>

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "rrc/Registry.hpp"
#include "ecs/Scene.hpp"
#include "core/LasReader.hpp"
#include "core/SplatReader.hpp"
#include "core/PlyReader.hpp"
#include "core/Services.hpp"

#include "app/scene/Components.hpp"

namespace app
{
    class EntityBuilder
    {
    public:
        EntityBuilder(ecs::Scene& scene, rrc::Registry& rrc, ecs::Entity parent = {})
            : scene_(scene), rrc_(rrc), entity_(scene.create(parent))
        {
        }

        ~EntityBuilder()
        {
            //build();
        }

        EntityBuilder(const EntityBuilder&) = delete;
        EntityBuilder& operator=(const EntityBuilder&) = delete;
        EntityBuilder(EntityBuilder&&) = delete;
        EntityBuilder& operator=(EntityBuilder&&) = delete;

        // Attach arbitrary component
        template<typename C, typename... Args>
        EntityBuilder& with(Args&&... args)
        {
            scene_.addComponent<C>(entity_, std::forward<Args>(args)...);


            return *this;
        }

        EntityBuilder& at(glm::vec3 position, glm::quat rotation = { 1,0,0,0 }, glm::vec3 scale = { 1,1,1 })
        {
            position_ = position;
            rotation_ = rotation;
            scale_ = scale;

            if (!scene_.hasComponent<LocalTransform>(entity_)) {
                scene_.addComponent<LocalTransform>(entity_, position_, rotation_, scale_);
            }
            else {
                auto& local = scene_.getComponent<LocalTransform>(entity_);
                local.trs.translation = position_;
                local.trs.rotation = rotation_;
                local.trs.scale = scale_;
                local.isDirty = true;
            }
            return *this;
        }


        EntityBuilder& asPointCloud(const std::filesystem::path& path)
        {
            return asRenderable<PointCloud>(File<Las>(path), core::LasReaderOptions{ true });
        }

        EntityBuilder& asGaussianSplat(const std::filesystem::path& path)
        {
            auto extension = path.extension().string();
            if (extension == ".ply")
            {
                return asRenderable<GaussianSplat>(File<Ply>(path), core::PlyReaderOptions{ true });
            }
            else if (extension == ".splat")
            {
                return asRenderable<GaussianSplat>(File<Splat>(path), core::SplatReaderOptions{ true });
            }

            throw std::runtime_error("Unsupported GaussianSplat extension: " + extension);
        }

        // As camera
        EntityBuilder& asCamera(uint32_t width, uint32_t height, float fov, float near, float far)
        {
            auto camera = rrc_.load<Camera>();

            float aspectRatio = static_cast<float>(width) / static_cast<float>(height);

            scene_.addComponent<ActiveCamera>(entity_, camera);
            // TODO: fov is not working in the shader, also viewport as vec2 - not great  
            scene_.addComponent<CameraParams>(entity_, fov, near, far,
                glm::vec2(width, height), aspectRatio);
            scene_.addComponent<FlyCameraController>(entity_);

            return *this;
        }

        ecs::Entity build()
        {
            auto world = rrc_.load<Transform>();
            //scene_.addComponent<LocalTransform>(entity_, position_, rotation_, scale_);
            scene_.addComponent<WorldTransform>(entity_, world);

            return entity_;
        }
        
    private:
        // As renderable
        template<typename Resource, typename File, typename... Options>
        EntityBuilder& asRenderable(const File& file, Options&&... opts)
        {
            auto geometry = rrc_.template load<Resource>(file);
            scene_.addComponent<Renderable<Resource>>(entity_, geometry);

            auto* registry = &rrc_;

            core::Services::instance().threadPool().enqueue(
                [geometry, registry, opts = std::make_tuple(std::forward<Options>(opts)...)]() mutable
                {
                    std::cout << "thread" << std::endl;
                    std::apply([&](auto&&... unpackedOpts) {
                        registry->convert<File, Vector<typename Resource::Geometry>>(geometry,
                            std::forward<decltype(unpackedOpts)>(unpackedOpts)...);
                        }, opts);
                }
            );

           /*rrc_.convert<File, Vector<typename Resource::Geometry>>(geometry,
                std::forward<Options>(opts)...);*/
            

            return *this;
        }

        ecs::Scene& scene_;
        rrc::Registry& rrc_;

        ecs::Entity entity_;

        glm::vec3 position_{ 0,0,0 };
        glm::quat rotation_{ 1,0,0,0 };
        glm::vec3 scale_{ 1,1,1 };
    };
}