#include "graphics/GpuProfiler.hpp"

#include <utility>

#include "core/Assert.hpp"
#include "core/Log.hpp"
#include "graphics/CommandEncoder.hpp"
#include "graphics/Device.hpp"

namespace graphics
{

GpuProfiler::GpuProfiler(Device& device)
	: device_(device)
{
	if (!device_.hasFeature(wgpu::FeatureName::TimestampQuery))
	{
		// TODO: standardize across logs, asserts and comments
		// capitalization of abbreviations and similiar things (e.g. Gpu, GPU).
		OP_LOG_WARN("TimestampQuery unsupported (Gpu profiling disabled)");

		return;
	}

	querySet_ = device_.createQuerySet(wgpu::QuerySetDescriptor{
		.label = "gpu_profiler",
		.type = wgpu::QueryType::Timestamp,
		.count = MAX_TIMESTAMP_QUERIES,
	});

	resolveBuffer_ = device_.createBuffer(wgpu::BufferDescriptor{
		.label = "gpu_profiler_resolve",
		.usage = wgpu::BufferUsage::QueryResolve | wgpu::BufferUsage::CopySrc,
		.size = MAX_TIMESTAMP_QUERIES * sizeof(std::uint64_t),
	});
}

void GpuProfiler::beginFrame()
{
	labels_.clear(); // left in moved-from state by the previous finishFrame
	cursor_ = 0;
}

std::optional<wgpu::PassTimestampWrites> GpuProfiler::profilePass(
	std::string_view label)
{
	if (!querySet_)
	{
		return std::nullopt;
	}

	if (cursor_ + QUERIES_PER_PASS > MAX_TIMESTAMP_QUERIES)
	{
		OP_LOG_WARN("GpuProfiler full ({} slots); '{}' left untimed",
			MAX_TIMESTAMP_QUERIES, label);

		return std::nullopt;
	}

	const std::uint32_t begin = cursor_;
	cursor_ += QUERIES_PER_PASS;

	labels_.push_back(label);

	return wgpu::PassTimestampWrites{
		.querySet = querySet_,
		.beginningOfPassWriteIndex = begin,
		.endOfPassWriteIndex = begin + 1,
	};
}

void GpuProfiler::resolveTimestamps(CommandEncoder& encoder)
{
	if (!querySet_ || cursor_ == 0)
	{
		return;
	}

	currentReadbackBuffer_ = takeAvailableReadbackBuffer();

	encoder.resolveQuerySet(querySet_, 0, cursor_, resolveBuffer_, 0);
	encoder.copyBuffer(
		resolveBuffer_, 0,
		currentReadbackBuffer_, 0,
		cursor_ * sizeof(std::uint64_t));
}

void GpuProfiler::finishFrame(TimingsCallback onTimings)
{
	if (!querySet_ || cursor_ == 0)
	{
		return;
	}

	const wgpu::Buffer buffer = currentReadbackBuffer_;
	const std::uint64_t byteSize =
		labels_.size() * QUERIES_PER_PASS * sizeof(std::uint64_t);

	buffer.MapAsync(wgpu::MapMode::Read, 0, byteSize,
		wgpu::CallbackMode::AllowProcessEvents,
		[this, buffer, byteSize, labels = std::move(labels_),
			onTimings = std::move(onTimings)](
			wgpu::MapAsyncStatus status, wgpu::StringView)
		{
			if (status == wgpu::MapAsyncStatus::Success)
			{
				const auto* timestampsNs = static_cast<const std::uint64_t*>(
					buffer.GetConstMappedRange(0, byteSize));
				OP_CHECK(timestampsNs && "GetConstMappedRange returned null");

				std::vector<PassTiming> timings;
				timings.reserve(labels.size());
				for (std::size_t pass = 0; pass < labels.size(); ++pass)
				{
					const std::uint64_t begin =
						timestampsNs[pass * QUERIES_PER_PASS];
					const std::uint64_t end =
						timestampsNs[pass * QUERIES_PER_PASS + 1];

					// GPUs occasionally report end < begin.
					// Clamp so the unsigned subtraction can't underflow
					// into a huge value.
					const std::uint64_t deltaNs = end > begin ? end - begin : 0;

					// Mirror the timestamps onto Tracy's timeline.
					tracyWgpu_.ensureContext(static_cast<std::int64_t>(begin));
					if (end >= begin)
					{
						tracyWgpu_.emitZone(labels[pass],
							static_cast<std::int64_t>(begin),
							static_cast<std::int64_t>(end));
					}

					// Wgpu timestamps are in nanoseconds.
					timings.push_back(PassTiming{
						.label = labels[pass],
						.durationMs =
							static_cast<double>(deltaNs) / 1'000'000.0,
					});
				}

				onTimings(timings);
				buffer.Unmap();
			}

			availableReadbackBuffers_.push_back(buffer);
		});
}

wgpu::Buffer GpuProfiler::takeAvailableReadbackBuffer()
{
	if (!availableReadbackBuffers_.empty())
	{
		wgpu::Buffer buffer = std::move(availableReadbackBuffers_.back());
		availableReadbackBuffers_.pop_back();

		return buffer;
	}

	return device_.createBuffer(wgpu::BufferDescriptor{
		.label = "gpu_profiler_readback",
		.usage = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead,
		.size = MAX_TIMESTAMP_QUERIES * sizeof(std::uint64_t),
	});
}

} // namespace graphics