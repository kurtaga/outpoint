#pragma once

#include "renderer/Allocator.hpp"
#include "renderer/VramAllocator.hpp"

namespace renderer
{
	// RAII wrapper around VramSegment
	struct VramHandle
	{
		// Must be a pointer, not reference so its moveable
		VramAllocator* vramAllocator = nullptr;
		VramSegment segment;

		VramHandle() = default;

		VramHandle(VramAllocator& vramAllocator_, VramSegment segment_)
			: vramAllocator(&vramAllocator_), segment(segment_)
		{
		}

		~VramHandle()
		{
			if (segment.isValid())
			{
				vramAllocator->free(segment);
			}
		}

		VramSegment& get() { return segment; }
		const VramSegment& get() const { return segment; }

		// NOTE: copying a VramHandle would duplicate ownership of the same GPU segment.
		// That would cause double frees and undefined behavior, so we delete copying.
		
		// Disable copy constructor
		// Called when initializing a new handle from another existing one:
		// VramHandle a = otherHandle;
		// VramHandle b(otherHandle);
		VramHandle(const VramHandle&) = delete;

		// Disable copy assignment operator
		// Called when assigning one existing handle to another:
		// VramHandle a = vram.create();
		// VramHandle b = vram.create();
		// b = a;
		VramHandle& operator=(const VramHandle&) = delete;

		// Moving transfers ownership of the GPU allocation from one handle to another.
		// This allows safe return-by-value and container storage without duplication.

		// Enable move constructor
		// Called when constructing a new handle from a temporary (rvalue):
		// VramHandle a = std::move(otherHandle);
		// VramHandle b(std::move(otherHandle));
		VramHandle(VramHandle&& other) noexcept
			: vramAllocator(other.vramAllocator), segment(other.segment)
		{
			other.vramAllocator = nullptr;
			other.segment = {};
		}

		// Enable move assignment operator
		// Called when assigning to an existing handle from a temporary (rvalue):
		// VramHandle a = vram.create();
		// VramHandle b = vram.create();
		// b = std::move(a);
		VramHandle& operator=(VramHandle&& other) noexcept
		{
			if (this != &other)
			{
				// Free old allocation if any
				if (segment.isValid() && vramAllocator)
				{
					vramAllocator->free(segment);
				}

				vramAllocator = other.vramAllocator;
				segment = other.segment;

				other.vramAllocator = nullptr;
				other.segment = {};
			}

			return *this;
		}
	};

	class Vram
	{
	public:
		explicit Vram(VramAllocator& vramAllocator)
			: vramAllocator_(vramAllocator)
		{
		}

		//template <typename T>
		std::optional<VramHandle> upload(BufferUsage usage, const void* data, size_t size)
		{
			//uint64_t size = data.size() * sizeof(T); // in bytes

			std::optional<VramSegment> segmentOpt = vramAllocator_.allocate(usage, size);

			if (!segmentOpt.has_value())
			{
				return std::nullopt;
			}

			VramHandle handle{ vramAllocator_, segmentOpt.value() };
			vramAllocator_.write(handle.get(), data, size);

			return handle;
		}

		void reclaim()
		{
			vramAllocator_.reclaim();
		}

	private:
		VramAllocator& vramAllocator_;
	};
}