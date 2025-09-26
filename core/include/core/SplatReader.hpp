#pragma once

#include <filesystem>
#include <vector>
#include <cstdint>
#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

namespace core
{
    struct SplatReaderOptions
    {
        bool centerOnZero = true;
    };

    class SplatReader
    {
    public:
        static void read(const std::filesystem::path& path, const SplatReaderOptions& options,
            size_t& count, std::vector<glm::vec3>& positions, std::vector<glm::vec3>& scales,
            std::vector<glm::quat>& rotations, std::vector<uint32_t>& colors);

    private:
        static glm::quat decodeQuaternion(const uint8_t* rot);

        static uint32_t decodeColor(const uint8_t* color);

        static std::vector<std::string> generateSHFieldNames();
    };
}