#pragma once

#include <filesystem>
#include <vector>
#include <cstdint>
#include <string>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "core/Gaussian.hpp"

namespace core
{
    struct SplatReaderOptions
    {
        bool centerOnZero = true;
    };

    static bool move = false; // debug only
    class SplatReader
    {
    public:
        static void read(const std::filesystem::path& path, const SplatReaderOptions& options,
            size_t& count, std::vector<Gaussian>& gaussians);

    private:
        static glm::quat decodeQuaternion(const uint8_t* rot);

        static uint32_t decodeColor(const uint8_t* color);

        static std::vector<std::string> generateSHFieldNames();
    };
}