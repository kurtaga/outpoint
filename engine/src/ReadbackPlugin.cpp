#include "engine/ReadbackPlugin.hpp"

#include <algorithm>
#include <cstring>
#include <ranges>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <variant>
#include <vector>

#include <entt/entt.hpp>

#include "core/Log.hpp"
#include "engine/Engine.hpp"
#include "engine/ExtractPlugin.hpp"
#include "engine/RenderPlugin.hpp"
#include "engine/ViewPlugin.hpp"
#include "graphics/CommandEncoder.hpp"
#include "graphics/Device.hpp"
#include "graphics/Resource.hpp"

namespace engine
{

namespace // anonymous
{

struct StagingBuffer
{
	graphics::Resource<wgpu::Buffer> buffer;
	bool taken = true;
	std::uint64_t framesUnused = 0;
};

struct StagingBufferPool
{
	std::unordered_map<std::uint64_t, std::vector<StagingBuffer>> bySizeBytes;

	graphics::Resource<wgpu::Buffer> acquire(
		std::uint64_t sizeBytes, const graphics::Device& device)
	{
		// .at() throws std::out_of_range,
		// while operator[] inserts an empty vector.
		std::vector<StagingBuffer>& stagingBuffers = bySizeBytes[sizeBytes];

		for (StagingBuffer& stagingBuffer : stagingBuffers)
		{
			if (!stagingBuffer.taken)
			{
				stagingBuffer.taken = true;
				stagingBuffer.framesUnused = 0;

				return stagingBuffer.buffer;
			}
		}

		return stagingBuffers
			.emplace_back(StagingBuffer{
				.buffer = device.createBuffer(wgpu::BufferDescriptor{
					.label = "staging_buffer",
					.usage =
						wgpu::BufferUsage::CopyDst | wgpu::BufferUsage::MapRead,
					.size = sizeBytes,
				}),
			})
			.buffer;
	}

	void release(const graphics::Resource<wgpu::Buffer>& buffer)
	{
		auto bucketIt = bySizeBytes.find(buffer->GetSize());
		if (bucketIt == bySizeBytes.end())
		{
			OP_LOG_WARN(
				"staging buffer with this size not present in the pool");
			return;
		}

		auto stagingBufferIt = std::ranges::find(bucketIt->second, buffer.id(),
			[](const StagingBuffer& stagingBuffer)
			{
				return stagingBuffer.buffer.id();
			});

		if (stagingBufferIt == bucketIt->second.end())
		{
			OP_LOG_WARN("staging buffer not present in the pool");
			return;
		}

		stagingBufferIt->taken = false;
		stagingBufferIt->framesUnused = 0;
	}

	void update(std::uint64_t maxFramesUnused)
	{
		for (auto& stagingBuffers : bySizeBytes | std::views::values)
		{
			for (StagingBuffer& stagingBuffer : stagingBuffers)
			{
				if (!stagingBuffer.taken)
				{
					stagingBuffer.framesUnused++;
				}
			}

			std::erase_if(stagingBuffers,
				[maxFramesUnused](const StagingBuffer& stagingBuffer)
				{
					return !stagingBuffer.taken &&
						stagingBuffer.framesUnused > maxFramesUnused;
				});
		}

		std::erase_if(bySizeBytes,
			[](const auto& bucket)
			{
				return bucket.second.empty();
			});
	}
};

std::uint64_t staging_size(const wgpu::Buffer& buffer)
{
	return buffer.GetSize();
}

std::uint32_t bytes_per_texel(wgpu::TextureFormat format)
{
	switch (format)
	{
		case wgpu::TextureFormat::R8Unorm:
			return 1;
		case wgpu::TextureFormat::R16Float:
		case wgpu::TextureFormat::Depth16Unorm:
			return 2;
		case wgpu::TextureFormat::R32Float:
		case wgpu::TextureFormat::R32Uint:
		case wgpu::TextureFormat::RGBA8Unorm:
		case wgpu::TextureFormat::BGRA8Unorm:
		case wgpu::TextureFormat::Depth32Float:
			return 4;
		case wgpu::TextureFormat::RGBA16Float:
			return 8;
		case wgpu::TextureFormat::RGBA32Float:
			return 16;
		default:
			OP_CHECK(false && "Unsupported readback format");
			return 0;
	}
}

std::uint32_t padded_row_bytes(std::uint32_t rowBytes)
{
	// copyTextureToBuffer needs every row to start on a 256 byte boundary.
	constexpr std::uint32_t COPY_ROW_ALIGNMENT = 256;

	return (rowBytes + COPY_ROW_ALIGNMENT - 1) / COPY_ROW_ALIGNMENT *
		COPY_ROW_ALIGNMENT;
}

std::uint64_t staging_size(const wgpu::Texture& texture)
{
	const std::uint32_t rowBytes =
		texture.GetWidth() * bytes_per_texel(texture.GetFormat());

	return std::uint64_t{padded_row_bytes(rowBytes)} * texture.GetHeight() *
		texture.GetDepthOrArrayLayers();
}

void prepare_staging_buffers(entt::registry& registry)
{
	auto& device = registry.ctx().get<graphics::Device>();
	auto& readbacks = registry.ctx().get<Readbacks>();
	auto& stagingBufferPool = registry.ctx().get<StagingBufferPool>();

	// TODO: better set max unused frames.
	stagingBufferPool.update(128);

	for (auto& readback : readbacks.toStage)
	{
		const std::uint64_t sizeBytes = std::visit(
			// auto makes it templated, thus compiled for both variants.
			[](const auto& resource)
			{
				return staging_size(resource);
			},
			readback.source);

		readback.buffer = stagingBufferPool.acquire(sizeBytes, device);

		readbacks.toMap.push_back(std::move(readback));
	}

	readbacks.toStage.clear();
}

void copy_source_to_staging_buffers(entt::registry& registry)
{
	auto& encoder = registry.ctx().get<graphics::CommandEncoder>();

	for (Readback& readback : registry.ctx().get<Readbacks>().toMap)
	{
		std::visit(
			[&]<typename T>(T&& source)
			{
				using Source = std::decay_t<T>;
				if constexpr (std::is_same_v<Source, wgpu::Buffer>)
				{
					encoder.copyBuffer(source, 0u, readback.buffer, 0,
						readback.buffer->GetSize());
				}
				else if constexpr (std::is_same_v<Source, wgpu::Texture>)
				{
					const std::uint32_t rowBytes =
						source.GetWidth() * bytes_per_texel(source.GetFormat());

					encoder.copyTextureToBuffer(
						wgpu::TexelCopyTextureInfo{
							.texture = source,
							// TODO: understand and correctly set this,
							// All is not always valid.
							.aspect = wgpu::TextureAspect::All,
						},
						wgpu::TexelCopyBufferInfo{
							.layout =
								{
									.bytesPerRow = padded_row_bytes(rowBytes),
									.rowsPerImage = source.GetHeight(),
								},
							.buffer = readback.buffer,
						},
						wgpu::Extent3D{
							source.GetWidth(),
							source.GetHeight(),
							source.GetDepthOrArrayLayers(),
						});
				}
			},
			readback.source);
	}
}

void map_staging_buffers(entt::registry& registry)
{
	auto& readbacks = registry.ctx().get<Readbacks>();

	for (Readback& readback : readbacks.toMap)
	{
		std::ignore = readback.buffer->MapAsync(wgpu::MapMode::Read, 0,
			readback.buffer->GetSize(), wgpu::CallbackMode::AllowProcessEvents,
			[](wgpu::MapAsyncStatus status, wgpu::StringView message)
			{
				if (status != wgpu::MapAsyncStatus::Success)
				{
					OP_LOG_WARN("readback failed to map: {}",
						std::string_view(message));
				}
			});

		readbacks.mapping.push_back(std::move(readback));
	}

	readbacks.toMap.clear();
}

void reverse_extract_staging_buffers_data(entt::registry& renderRegistry)
{
	auto& readbacks = renderRegistry.ctx().get<Readbacks>();
	auto& stagingBufferPool = renderRegistry.ctx().get<StagingBufferPool>();
	auto& dispatcher = renderRegistry.ctx().get<entt::dispatcher>();

	std::erase_if(readbacks.mapping,
		[&](Readback& readback)
		{
			switch (readback.buffer->GetMapState())
			{
				case wgpu::BufferMapState::Pending:
				{
					return false;
				}
				case wgpu::BufferMapState::Mapped:
				{
					// GetSize() is uint64_t, size_t is 32-bit on wasm32.
					const auto size =
						static_cast<std::size_t>(readback.buffer->GetSize());
					const auto* bytes = static_cast<const std::byte*>(
						readback.buffer->GetConstMappedRange(0, size));

					ReadbackCompleteEvent event{
						.data = std::move(readback.data),
						.bytes = std::span{bytes, size},
					};

					if (const auto* texture =
							std::get_if<wgpu::Texture>(&readback.source))
					{
						event.width = texture->GetWidth();
						event.height = texture->GetHeight();
						event.bytesPerRow = padded_row_bytes(event.width *
							bytes_per_texel(texture->GetFormat()));
					}

					dispatcher.trigger(std::move(event));

					readback.buffer->Unmap();

					break;
				}
				case wgpu::BufferMapState::Unmapped:
				{
					break;
				}
			}

			stagingBufferPool.release(readback.buffer);

			return true;
		});
}

} // anonymous namespace

void ReadbackPlugin::require(Engine& engine)
{
	OP_REQUIRE_PLUGIN(ReadbackPlugin, RenderPlugin);
}

void ReadbackPlugin::build(Engine& engine)
{
	engine.registry<Render>().ctx().emplace<StagingBufferPool>();
	engine.registry<Render>().ctx().emplace<Readbacks>();

	OP_ADD_SYSTEM(Render, Extract, reverse_extract_staging_buffers_data);

	OP_ADD_SYSTEM(Render, Prepare, prepare_staging_buffers);
	OP_ADD_SYSTEM(Render, PostDraw, copy_source_to_staging_buffers)
		.before<SubmitSet>();
	OP_ADD_SYSTEM(Render, PostDraw, map_staging_buffers).after<SubmitSet>();
}

} // namespace engine
