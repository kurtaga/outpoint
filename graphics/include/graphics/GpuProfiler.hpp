#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include <webgpu/webgpu_cpp.h>

#include "graphics/detail/TracyWgpu.hpp"

namespace graphics
{

// Forward declarations.
class Device;
class CommandEncoder;

struct PassTiming
{
	std::string_view label;
	double durationMs = 0.0;
};

class GpuProfiler
{
public:
	static constexpr std::uint32_t QUERIES_PER_PASS = 2;

	static constexpr std::uint32_t MAX_TIMESTAMP_QUERIES = 128;

	using TimingsCallback = std::function<void(std::span<const PassTiming>)>;

	explicit GpuProfiler(Device& device);

	void beginFrame();

	[[nodiscard]] std::optional<wgpu::PassTimestampWrites> profilePass(
		std::string_view label = {});

	void resolveTimestamps(CommandEncoder& encoder);

	void finishFrame(TimingsCallback onTimings);

private:
	[[nodiscard]] wgpu::Buffer takeAvailableReadbackBuffer();

	Device& device_;

	wgpu::QuerySet querySet_;
	wgpu::Buffer resolveBuffer_;

	std::vector<wgpu::Buffer> availableReadbackBuffers_;
	wgpu::Buffer currentReadbackBuffer_;

	std::vector<std::string_view> labels_;
	std::uint32_t cursor_ = 0;

	TracyWgpu tracyWgpu_;
};

} // namespace graphics