#pragma once

#include <cstdint>

#include "core/LasReader.hpp"
#include "core/Utils.hpp"
#include "resources/representations/LasFile.hpp"
#include "resources/representations/PointCloudCpu.hpp"

namespace resources
{
    struct LasFileToPointCloudCpu
    {
        core::LasReaderOptions options{};

        void operator()(LasFile& from, PointCloudCpu& to) const
        {
            std::cout << "LasFile to PointCloudCpu" << std::endl;
            
            std::vector<float> positions;
            std::vector<uint16_t> r;
            std::vector<uint16_t> g;
            std::vector<uint16_t> b;
            std::vector<uint16_t> a;
            size_t count;

            // In-place read
            core::LasReader::read(from.path, options, count, positions, r, g, b, a);

            to.points.reserve(count);

            for (int i = 0; i < count; i++)
            {
                uint32_t packedColor = core::pack_rgba8(
                    core::u16_to_u8(r[i]),
                    core::u16_to_u8(g[i]),
                    core::u16_to_u8(b[i]),
                    core::u16_to_u8(a[i])
                );

                to.points.push_back({
                    positions[3 * i + 0],
                    positions[3 * i + 1],
                    positions[3 * i + 2],
                    packedColor
                });
            }
        }
    };
}