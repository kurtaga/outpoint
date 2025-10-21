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

            json j;
            file >> j;
            Scene scene{};
            
            if (j.contains("camera"))
            {
                const auto& jCamera = j["camera"];

                CameraObject cameraObj;

                cameraObj.trs = parseTrs(jCamera["trs"]);
                cameraObj.fov = jCamera["fov"].get<float>();
                cameraObj.near = jCamera["near"].get<float>();
                cameraObj.far = jCamera["far"].get<float>();

                scene.add(cameraObj);
            }

            float tileSize = j.value("tileSize", 100.0f);
            glm::quat rot = glm::quat{ 0.7071f, -0.7071f, 0.0f, 0.0f };
            glm::vec3 scale(1.0f);

            for (auto& jTile : j["tiles"])
            {
                RenderableObject tile;

                tile.path = jTile["path"].get<std::string>();

                auto coord = jTile["coord"];
                glm::vec2 grid(coord[0].get<float>(), coord[1].get<float>());

                // Compute tile world position (grid -> world)
                glm::vec3 position(grid.x * tileSize, 0.0f, grid.y * tileSize);

                tile.trs.translation = position;
                tile.trs.rotation = rot;
                tile.trs.scale = scale;

                // Optional: give each tile a default bbox (tileSize box)
                float half = tileSize * 0.5f;
                tile.bbox.min = { -half, -half, -half };
                tile.bbox.max = { half,  half,  half };

                scene.add(tile);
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