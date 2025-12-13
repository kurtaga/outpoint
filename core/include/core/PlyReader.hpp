#pragma once

#include <string>
#include <vector>
#include <filesystem>
#include <stdexcept>
#include <fstream>

#define TINYPLY_IMPLEMENTATION
#include <tinyply/tinyply.h>

namespace core
{

    struct PlyReaderOptions
    {
        bool centerOnZero = true;
    };

    class PlyReader
    {
    public:
        // TODO: refactor
        static void read(const std::filesystem::path& path, PlyReaderOptions& options,
            size_t& count, std::vector<float>& positions, std::vector<float>& scales,
            std::vector<float>& rotations, std::vector<float>& opacities,
            std::vector<float>& sh_dc, std::vector<float>& sh_rest)
        {
            std::ifstream ss(path, std::ios::binary);
            if (!ss.is_open())
            {
                throw std::runtime_error("Failed to open PLY file: " + path.string());
            }

            tinyply::PlyFile file;
            if (!file.parse_header(ss))
            {
                throw std::runtime_error("Invalid PLY header: " + path.string());
            }

            std::shared_ptr<tinyply::PlyData> pos, sca, rot, opa, dc, rest;

            try { pos = file.request_properties_from_element("vertex", { "x","y","z" }); }
            catch (...) {}
            try { sca = file.request_properties_from_element("vertex", { "scale_0","scale_1","scale_2" }); }
            catch (...) {}
            try { rot = file.request_properties_from_element("vertex", { "rot_0","rot_1","rot_2","rot_3" }); }
            catch (...) {}
            try { opa = file.request_properties_from_element("vertex", { "opacity" }); }
            catch (...) {}
            try { dc = file.request_properties_from_element("vertex", { "f_dc_0","f_dc_1","f_dc_2" }); }
            catch (...) {}

            try {
                std::vector<std::string> restKeys;
                for (int i = 0; i < 45; ++i) restKeys.push_back("f_rest_" + std::to_string(i));
                rest = file.request_properties_from_element("vertex", restKeys);
            }
            catch (...) {}

            file.read(ss);

            count = pos ? pos->count : 0;
            if (count == 0)
                throw std::runtime_error("PLY has no vertices: " + path.string());

            if (pos) {
                positions.resize(3 * count);
                std::memcpy(positions.data(), pos->buffer.get(), pos->buffer.size_bytes());

                if (options.centerOnZero && !positions.empty())
                {
                    float minX = std::numeric_limits<float>::max();
                    float minY = std::numeric_limits<float>::max();
                    float minZ = std::numeric_limits<float>::max();
                    float maxX = std::numeric_limits<float>::lowest();
                    float maxY = std::numeric_limits<float>::lowest();
                    float maxZ = std::numeric_limits<float>::lowest();
                    for (size_t i = 0; i < count; ++i) {
                        float x = positions[3 * i + 0], y = positions[3 * i + 1], z = positions[3 * i + 2];
                        minX = std::min(minX, x); minY = std::min(minY, y); minZ = std::min(minZ, z);
                        maxX = std::max(maxX, x); maxY = std::max(maxY, y); maxZ = std::max(maxZ, z);
                    }
                    float cx = 0.5f * (minX + maxX), cy = 0.5f * (minY + maxY), cz = 0.5f * (minZ + maxZ);
                    for (size_t i = 0; i < count; ++i) {
                        positions[3 * i + 0] -= cx;
                        positions[3 * i + 1] -= cy;
                        positions[3 * i + 2] -= cz;
                    }
                }
            }

            if (sca) { scales.resize(3 * count); std::memcpy(scales.data(), sca->buffer.get(), sca->buffer.size_bytes()); }
            if (rot) { rotations.resize(4 * count); std::memcpy(rotations.data(), rot->buffer.get(), rot->buffer.size_bytes()); }
            if (opa) { opacities.resize(count);   std::memcpy(opacities.data(), opa->buffer.get(), opa->buffer.size_bytes()); }
            if (dc) { sh_dc.resize(3 * count);     std::memcpy(sh_dc.data(), dc->buffer.get(), dc->buffer.size_bytes()); }
            if (rest) { sh_rest.resize(45 * count);  std::memcpy(sh_rest.data(), rest->buffer.get(), rest->buffer.size_bytes()); }

            // Debug: print first vertex
            std::cout << "First PLY vertex: pos("
                << positions[0] << "," << positions[1] << "," << positions[2] << ") "
                << "scale(" << (scales.empty() ? 0 : scales[0]) << ","
                << (scales.empty() ? 0 : scales[1]) << ","
                << (scales.empty() ? 0 : scales[2]) << ") "
                << "opacity=" << (opacities.empty() ? 1 : opacities[0]) << std::endl;
        }

    };
}