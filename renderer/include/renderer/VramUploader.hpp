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

		~VramHandle();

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
		VramHandle(VramHandle&& other) noexcept;

		// Enable move assignment operator
		// Called when assigning to an existing handle from a temporary (rvalue):
		// VramHandle a = vram.create();
		// VramHandle b = vram.create();
		// b = std::move(a);
		VramHandle& operator=(VramHandle&& other) noexcept;

		// Getters
		VramSegment& get() { return segment; }

		const VramSegment& get() const { return segment; }
	};

	// TODO: separate VramReader class?
	// TODO: add staging ring buffer support
	class VramUploader
	{
	public:
		explicit VramUploader(VramAllocator& vramAllocator)
			: vramAllocator_(vramAllocator)
		{
		}

		//template <typename T>
		std::optional<VramHandle> upload(BufferUsage usage, const void* data, size_t size);

		void reclaim();

	private:
		VramAllocator& vramAllocator_;
	};
}