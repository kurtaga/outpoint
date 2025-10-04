#pragma once

#include <filesystem>
#include <fstream>

#include <nlohmann/json.hpp>

#include "app/scene/Scene.hpp"

namespace app
{
	class SceneLoader
	{
    public:
		//SceneLoader() = default;
		//~SceneLoader() = default;

		//// No copying
		//SceneLoader(const SceneLoader&) = delete;
		//SceneLoader& operator=(const SceneLoader&) = delete;

		//// Allow moving
		//SceneLoader(SceneLoader&&) noexcept = default;
		//SceneLoader& operator=(SceneLoader&&) noexcept = default;

        static Scene load(const std::filesystem::path& path)
        {
            using json = nlohmann::json;

            std::ifstream file(path);
            if (!file.is_open())
                throw std::runtime_error("Could not open scene file: " + path.string());

            json j; file >> j;
            Scene scene{};

            for (auto& jo : j["objects"])
            {
                std::string type = jo["type"].get<std::string>();

                if (type == "Camera")
                {
                    CameraObject object;

                    object.trs = parseTrs(jo["trs"]);
                    object.fov = jo["fov"];
                    object.near = jo["near"];
                    object.far = jo["far"];

                    scene.add(object);
                }
                else if (type == "PointCloud")
                {
                    RenderableObject object;

                    object.path = jo["path"].get<std::string>();
                    object.bbox.min = { jo["bbox"][0], jo["bbox"][1], jo["bbox"][2] };
                    object.bbox.max = { jo["bbox"][3], jo["bbox"][4], jo["bbox"][5] };

                    object.trs = parseTrs(jo["trs"]);

                    scene.add(object);
                }
                else
                {
                    throw std::runtime_error("Unknown object type: " + type);
                }
            }

            return scene;
        }

        static Trs parseTrs(const nlohmann::json& j)
        {
            Trs trs;

            if (j.contains("position"))
            {
                trs.translation = {
                    j["position"][0].get<float>(),
                    j["position"][1].get<float>(),
                    j["position"][2].get<float>()
                };
            }

            if (j.contains("rotation"))
            {
                // Assuming [w, x, y, z] order in JSON
                trs.rotation = glm::quat{
                    j["rotation"][0].get<float>(), // w
                    j["rotation"][1].get<float>(), // x
                    j["rotation"][2].get<float>(), // y
                    j["rotation"][3].get<float>()  // z
                };
            }

            if (j.contains("scale"))
            {
                trs.scale = {
                    j["scale"][0].get<float>(),
                    j["scale"][1].get<float>(),
                    j["scale"][2].get<float>()
                };
            }

            return trs;
        }

	};
}