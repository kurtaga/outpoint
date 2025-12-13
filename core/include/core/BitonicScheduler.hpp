#pragma once

#include <cstdint>
#include <vector>

namespace core
{
    struct BitonicStage
    {
        uint32_t elementCount;
        uint32_t blockSize;
        uint32_t compareDistance;
        uint32_t direction;
    };

    // TODO: comment and refactor
    class BitonicScheduler
    {
    public:
        BitonicScheduler(size_t elementCount, uint32_t stageStride = 256);

        void generate();

        std::vector<std::byte> serialize() const;

        template<typename Fn>
        void forEachStage(Fn&& fn) const
        {
            for (size_t i = 0; i < stages_.size(); i++)
            {
                fn(stages_[i], static_cast<uint32_t>(i * stageStride_));
            }
        }

        // Accessors
        size_t size() const; // byte size

    private:
        uint32_t elementCount_;
        uint32_t stageStride_;
        std::vector<BitonicStage> stages_;
    };
}