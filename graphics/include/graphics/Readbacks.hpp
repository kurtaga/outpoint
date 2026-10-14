#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <span>
#include <unordered_map>
#include <vector>

#include <webgpu/webgpu_cpp.h>

namespace graphics
{

class CommandEncoder;
class Device;

class Readbacks
{
public:
	// TODO: understand C++23 std::move_only_function better.
	using Callback = std::move_only_function<void(std::span<const std::byte>)>;

	explicit Readbacks(Device& device)
		: device_(device)
	{
	}

	void request(const CommandEncoder& encoder, const wgpu::Buffer& source,
		std::uint64_t sourceOffsetBytes, std::uint64_t sizeBytes,
		Callback onComplete);

	void map();

	void collect();

private:
	struct Request
	{
		wgpu::Buffer staging;
		std::uint64_t sizeBytes = 0;
		Callback onComplete;
		bool isPendingMap = true;
		bool isDone = false;
		// Distinct from isDone so a failed map still releases its buffer
		// instead of leaking it out of the pool forever.
		bool isMapped = false;
	};

	struct Pooled
	{
		wgpu::Buffer buffer;
		bool isInUse = false;
		std::uint32_t framesUnused = 0;
	};

	[[nodiscard]] wgpu::Buffer acquire(std::uint64_t sizeBytes);

	void release(std::uint64_t sizeBytes, const wgpu::Buffer& buffer);

	void age();

	Device& device_;

	std::unordered_map<std::uint64_t, std::vector<Pooled>> pool_;
	std::vector<std::shared_ptr<Request>> pending_;

	// Must exceed the real map latency, or a buffer is destroyed the frame
	// before it would have been reused.
	std::uint32_t maxUnusedFrames_ = 10;
};

} // namespace graphics
