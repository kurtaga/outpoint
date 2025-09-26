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

#include "core/Utils.hpp"

namespace core
{
    // TODO: currently reads as whole AoS gaussians, not SoA
    // same goes for LasReader, basically research which is the optimal reading strategy
    // since if you read SoA and then transform to AoS its slow, but on the other hand
    // reader should be dumb and maybe SoA is semantically better
    void SplatReader::read(const std::filesystem::path& path, const SplatReaderOptions& options,
        size_t& count, std::vector<glm::vec3>& positions, std::vector<glm::vec3>& scales,
        std::vector<glm::quat>& rotations, std::vector<uint32_t>& colors)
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
        count = n;

        positions.reserve(n);
        scales.reserve(n);
        rotations.reserve(n);
        colors.reserve(n);

        for (size_t i = 0; i < n; i++)
        {
            float position[3];
            float scale[3];
            uint8_t color[4];
            uint8_t rotation[4];

            file.read(reinterpret_cast<char*>(position), sizeof(position));
            file.read(reinterpret_cast<char*>(scale), sizeof(scale));
            file.read(reinterpret_cast<char*>(color), sizeof(color));
            file.read(reinterpret_cast<char*>(rotation), sizeof(rotation));

            positions.push_back(glm::make_vec3(position));
            scales.push_back(glm::make_vec3(scale));
            colors.push_back(decodeColor(color));
            rotations.push_back(decodeQuaternion(rotation));
        }

        if (options.centerOnZero && !positions.empty())
        {
            glm::vec3 min = positions[0];
            glm::vec3 max = positions[0];

            for (auto& p : positions)
            {
                min = glm::min(min, p);
                max = glm::max(max, p);
            }

            glm::vec3 center = 0.5f * (min + max);
            for (auto& p : positions)
            {
                p -= center;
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