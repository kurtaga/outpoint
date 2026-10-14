#include "graphics/Readbacks.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

#include "core/Assert.hpp"
#include "core/Log.hpp"
#include "graphics/CommandEncoder.hpp"
#include "graphics/Device.hpp"

namespace graphics
{

void Readbacks::request(const CommandEncoder& encoder,
	const wgpu::Buffer& source, std::uint64_t sourceOffsetBytes,
	std::uint64_t sizeBytes, Callback onComplete)
{
	OP_CHECK(sizeBytes > 0 && sizeBytes % 4 == 0 &&
		"Readback size must be a non-zero multiple of 4");

	wgpu::Buffer staging = acquire(sizeBytes);

	encoder.copyBuffer(source, sourceOffsetBytes, staging, 0, sizeBytes);

	pending_.push_back(std::make_shared<Request>(Request{
		.staging = std::move(staging),
		.sizeBytes = sizeBytes,
		.onComplete = std::move(onComplete),
	}));
}

void Readbacks::map()
{
	for (const std::shared_ptr<Request>& request : pending_)
	{
		if (!request->isPendingMap)
		{
			continue;
		}

		request->isPendingMap = false;

		// The record is captured, not this, so the callback stays valid even
		// if it only ever fires after everything else has moved on.
		request->staging.MapAsync(wgpu::MapMode::Read, 0, request->sizeBytes,
			wgpu::CallbackMode::AllowProcessEvents,
			[request](wgpu::MapAsyncStatus status, wgpu::StringView message)
			{
				request->isDone = true;
				request->isMapped = status == wgpu::MapAsyncStatus::Success;

				if (!request->isMapped)
				{
					OP_LOG_WARN("readback failed to map: {}",
						std::string_view(message));
				}
			});
	}
}

void Readbacks::collect()
{
	// Taken out of pending_ up front, so a callback that starts another
	// readback cannot push into the container being iterated.
	std::vector<std::shared_ptr<Request>> done;

	std::erase_if(pending_, [&done](const std::shared_ptr<Request>& request)
	{
		if (!request->isDone)
		{
			return false;
		}

		done.push_back(request);
		return true;
	});

	for (const std::shared_ptr<Request>& request : done)
	{
		if (request->isMapped)
		{
			const auto* bytes = static_cast<const std::byte*>(
				request->staging.GetConstMappedRange(0, request->sizeBytes));

			if (request->onComplete)
			{
				request->onComplete(std::span{ bytes, request->sizeBytes });
			}

			request->staging.Unmap();
		}

		// After the callback, so a readback started from inside it cannot be
		// handed the buffer that is still mapped here.
		release(request->sizeBytes, request->staging);
	}

	age();
}

wgpu::Buffer Readbacks::acquire(std::uint64_t sizeBytes)
{
	// operator[] inserts an empty vector for a new size, which is what we
	// actually want in this case.
	std::vector<Pooled>& entries = pool_[sizeBytes];

	for (Pooled& entry : entries)
	{
		if (!entry.isInUse)
		{
			entry.isInUse = true;
			entry.framesUnused = 0;

			return entry.buffer;
		}
	}

	wgpu::Buffer buffer = device_.createBuffer(wgpu::BufferDescriptor{
		.label = "readback_staging",
		.usage = wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead,
		.size = sizeBytes,
	});

	entries.push_back(Pooled{
		.buffer = buffer,
		.isInUse = true,
	});

	return buffer;
}

void Readbacks::release(std::uint64_t sizeBytes, const wgpu::Buffer& buffer)
{
	auto it = pool_.find(sizeBytes);
	if (it == pool_.end())
	{
		OP_LOG_WARN("released a staging buffer of untracked size {}",
			sizeBytes);
		return;
	}

	for (Pooled& entry : it->second)
	{
		if (entry.buffer.Get() == buffer.Get())
		{
			entry.isInUse = false;
			entry.framesUnused = 0;

			return;
		}
	}

	OP_LOG_WARN("released a staging buffer the pool did not allocate");
}

void Readbacks::age()
{
	auto it = pool_.begin();
	while (it != pool_.end())
	{
		std::vector<Pooled>& entries = it->second;

		for (Pooled& entry : entries)
		{
			entry.framesUnused = entry.isInUse ? 0 : entry.framesUnused + 1;
		}

		std::erase_if(entries, [this](const Pooled& entry)
		{
			return !entry.isInUse && entry.framesUnused > maxUnusedFrames_;
		});

		if (entries.empty())
		{
			it = pool_.erase(it);
		}
		else
		{
			it++;
		}
	}
}

} // namespace graphics
