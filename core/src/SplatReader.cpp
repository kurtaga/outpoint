#include "core/SplatReader.hpp"

#include <filesystem>
#include <vector>
#include <cstdint>
#include <string>
#include <fstream>
#include <iostream>
#include <algorithm>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "core/Gaussian.hpp"
#include "core/Utils.hpp"

namespace core
{
    // TODO: currently reads as whole AoS gaussians, not SoA
    // same goes for LasReader, basically research which is the optimal reading strategy
    // since if you read SoA and then transform to AoS its slow, but on the other hand
    // reader should be dumb and maybe SoA is semantically better
    void SplatReader::read(const std::filesystem::path& path, const SplatReaderOptions& options,
        size_t& count, std::vector<Gaussian>& gaussians)
    {
        std::ifstream file(path, std::ios::binary);
        if (!file)
        {
            throw std::runtime_error("Failed to open splat file: " + path.string());
        }

        file.seekg(0, std::ios::end);
        std::streamsize size = file.tellg();
        file.seekg(0, std::ios::beg);

        if (size % 32 != 0)
        {
            throw std::runtime_error("Invalid splat file (size not divisible by 32)");
        }

        const size_t n = size / 32;
        gaussians.reserve(n);
        count = n;

        for (size_t i = 0; i < n; ++i)
        {
            float pos[3], scale[3];
            uint8_t color[4], rot[4];
            file.read(reinterpret_cast<char*>(pos), sizeof(pos));
            file.read(reinterpret_cast<char*>(scale), sizeof(scale));
            file.read(reinterpret_cast<char*>(color), sizeof(color));
            file.read(reinterpret_cast<char*>(rot), sizeof(rot));

            Gaussian g;
            //g.position = (glm::vec3(pos) - offset);
            g.position = glm::make_vec3(pos);
            g.scale = glm::make_vec3(scale);
            g.sh_dc = decodeColor(color);
            //g.opacity = color[3] / 255.0f;
            g.rotation = decodeQuaternion(rot);

            gaussians.push_back(g);
        }


        if (options.centerOnZero)
        {
            // Compute bounding box center
            glm::vec3 min = gaussians[0].position;
            glm::vec3 max = gaussians[0].position;

            for (auto& g : gaussians)
            {
                min = glm::min(min, g.position);
                max = glm::max(max, g.position);
            }

            std::cout << "bool: " << move << std::endl;
            glm::vec3 center(0.0f);

            // Debug only
            if (move)
            {
                center = 0.5f * (min + max) + glm::vec3(-12.0f, 1.0f, -15.0f);
            }
            else
            {
                center = 0.5f * (min + max);
            }
            move = true;

            for (auto& g : gaussians) {
                g.position -= center;
            }
        }
    }

    glm::quat SplatReader::decodeQuaternion(const uint8_t* rot)
    {
        return glm::normalize(glm::quat(
            (rot[3] - 128.0f) / 128.0f, // w
            (rot[0] - 128.0f) / 128.0f, // x
            (rot[1] - 128.0f) / 128.0f, // y
            (rot[2] - 128.0f) / 128.0f  // z
        ));
    }

    uint32_t SplatReader::decodeColor(const uint8_t* color)
    {
        return pack_rgba8(color[0], color[1], color[2], color[3]);
        //return pack_rgba8(255, 0, 0, color[3]);

    }

    std::vector<std::string> SplatReader::generateSHFieldNames()
    {
        std::vector<std::string> names(45);
        for (int i = 0; i < 45; ++i)
            names[i] = "f_rest_" + std::to_string(i);
        return names;
    }
}