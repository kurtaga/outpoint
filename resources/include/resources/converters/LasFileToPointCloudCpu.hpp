#pragma once

#include "core/LasReader.hpp"

#include "resources/representations/LasFile.hpp"
#include "resources/representations/PointCloudCpu.hpp"

namespace resources
{

    struct LasFileToPointCloudCpu
    {
        core::LasReader::Options options{};

        void operator()(LasFile& from, PointCloudCpu& to) const
        {
            std::cout << "las to cpu" << std::endl;
            
            std::vector<float> positions;
            std::vector<uint32_t> colors;
            size_t count;

            core::LasReader::read(from.path, count, positions, colors, options);

            to.points.reserve(count);

            for (int i = 0; i < count; i++)
            {
                to.points.push_back({
                    positions[3 * i + 0],
                    positions[3 * i + 1],
                    positions[3 * i + 2],
                    colors[i]
                });
            }
        }
    };

}