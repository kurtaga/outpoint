#pragma once
#pragma once

#include <cstdint>

#include "core/SplatReader.hpp"
#include "core/Utils.hpp"
#include "rc/r/File.hpp"
#include "rc/r/VectorCpu.hpp"

namespace rc
{
    struct FileToGaussianSplatCpu
    {
        core::SplatReaderOptions options{};

        void operator()(SplatFile& from, GaussianSplatCpu& to) const
        {
            std::cout << "File to GaussianSplatCpu" << std::endl;

            std::vector<core::Gaussian> gaussians;
            size_t count;

            // In-place read
            {
                core::SplatReader::read(from.path, options, count, gaussians);
            }

            to.data = gaussians;
        }
    };
}