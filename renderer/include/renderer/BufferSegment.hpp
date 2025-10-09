#pragma once
#include <utility>
#include <cstdint>

namespace renderer
{
    class BufferPage;
    class Buffer;

    struct BufferSegment
    {
        BufferPage* bufferPage = nullptr;
        uint64_t offset = 0;
        uint64_t size = 0;

        BufferSegment() noexcept = default;

        BufferSegment(BufferPage* page, uint64_t offset, uint64_t size) noexcept
            : bufferPage(page), offset(offset), size(size) {
        }

        // move-only
        BufferSegment(const BufferSegment&) = delete;
        BufferSegment& operator=(const BufferSegment&) = delete;

        BufferSegment(BufferSegment&& other) noexcept { *this = std::move(other); }
        BufferSegment& operator=(BufferSegment&& other) noexcept {
            bufferPage = std::exchange(other.bufferPage, nullptr);
            offset = std::exchange(other.offset, 0);
            size = std::exchange(other.size, 0);
            return *this;
        }

        bool valid() const noexcept;

        void invalidate() noexcept {
            bufferPage = nullptr;
            offset = 0;
            size = 0;
        }

        Buffer& buffer() const;
    };
}
