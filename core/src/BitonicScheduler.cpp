#include "core/BitonicScheduler.hpp"

#include <cstdint>
#include <vector>

namespace core
{
    BitonicScheduler::BitonicScheduler(size_t elementCount, uint32_t stageStride)
        : elementCount_(elementCount), stageStride_(stageStride)
    {
        generate();
    }

    void BitonicScheduler::generate()
    {
        stages_.clear();

        for (uint32_t k = 2; k <= elementCount_; k <<= 1)
        {
            for (uint32_t j = k >> 1; j > 0; j >>= 1)
            {
                stages_.push_back(BitonicStage{ elementCount_, k, j, 0 });
            }
        }
    }

    std::vector<std::byte> BitonicScheduler::serialize() const
    {
        std::vector<std::byte> blob(size());

        for (size_t i = 0; i < stages_.size(); ++i)
        {
            std::memcpy(blob.data() + i * stageStride_, &stages_[i], sizeof(BitonicStage));
        }

        return blob;
    }


    size_t BitonicScheduler::size() const
    { 
        return stages_.size() * stageStride_;
    }
}