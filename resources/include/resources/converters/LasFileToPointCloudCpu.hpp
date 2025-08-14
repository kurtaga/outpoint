#pragma once

#include "core/LasReader.hpp"

#include "resources/representations/LasFile.hpp"
#include "resources/representations/PointCloudCpu.hpp"

namespace resources
{

    struct LasToPointCloudCpu
    {
        core::LasReader::Options options{};

        void operator()(LasFile& from, PointCloudCpu& to) const
        {
            std::cout << "las to cpu" << std::endl;
            core::LasReader::read(from.path, to.positions, to.colors, options);
        }
    };

}