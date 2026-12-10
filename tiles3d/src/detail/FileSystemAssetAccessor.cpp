#include "tiles3d/detail/FileSystemAssetAccessor.hpp"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

#include <CesiumAsync/AsyncSystem.h>
#include <CesiumAsync/HttpHeaders.h>
#include <CesiumAsync/IAssetAccessor.h>
#include <CesiumAsync/IAssetRequest.h>
#include <CesiumAsync/IAssetResponse.h>

#include <tracy/Tracy.hpp>

namespace tiles3d
{

namespace // anonymous
{

class FileSystemAssetResponse final : public CesiumAsync::IAssetResponse
{
public:
	FileSystemAssetResponse(std::uint16_t statusCode,
		std::vector<std::byte> data)
		: statusCode_{ statusCode }, data_{ std::move(data) }
	{
	}

	std::uint16_t statusCode() const override { return statusCode_; }

	std::string contentType() const override { return {}; }

	const CesiumAsync::HttpHeaders& headers() const
	override { return headers_; }

	std::span<const std::byte> data() const override { return data_; }

private:
	std::uint16_t statusCode_;
	std::vector<std::byte> data_;
	CesiumAsync::HttpHeaders headers_;
};

class FileSystemAssetRequest final : public CesiumAsync::IAssetRequest
{
public:
	FileSystemAssetRequest(std::string url, std::uint16_t statusCode,
		std::vector<std::byte> data)
		: url_{ std::move(url) }, response_{ statusCode, std::move(data) }
	{
	}

	const std::string& method() const override { return method_; }

	const std::string& url() const override { return url_; }

	const CesiumAsync::HttpHeaders& headers() const
	override { return headers_; }

	const CesiumAsync::IAssetResponse* response() const override
	{
		return &response_;
	}

private:
	const std::string method_ = "GET";
	std::string url_;
	CesiumAsync::HttpHeaders headers_;
	FileSystemAssetResponse response_;
};

CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>>
readFromFileSystem(const CesiumAsync::AsyncSystem& asyncSystem,
	const core::FileSystem& fileSystem, std::string url)
{
	// CesiumAsync::AsyncSystem::runInWorkerThread runs in core::ThreadPool.
	return asyncSystem.runInWorkerThread(
		[&fileSystem, url = std::move(url)]() mutable
			-> std::shared_ptr<CesiumAsync::IAssetRequest>
		{
			ZoneScopedN("Read tile");
			ZoneText(url.data(), url.size());

			std::optional<std::vector<std::byte>> bytes =
				fileSystem.readBytes(url);

			// readBytes == std::nullopt becomes a 404, so cesium-native
			// handles this gracefully.
			const std::uint16_t statusCode = bytes ? 200 : 404;

			return std::make_shared<FileSystemAssetRequest>(
				std::move(url), statusCode,
				std::move(bytes).value_or(std::vector<std::byte>{}));
		});
}

} // anonymous namespace

CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>>
FileSystemAssetAccessor::get(const CesiumAsync::AsyncSystem& asyncSystem,
	const std::string& url,
	const std::vector<CesiumAsync::IAssetAccessor::THeader>& headers)
{
	if (fileSystem_.hasMountFor(url))
	{
		return readFromFileSystem(asyncSystem, fileSystem_, url);
	}

	return fallbackAssetAccessor_->get(asyncSystem, url, headers);
}

CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>>
FileSystemAssetAccessor::request(
	const CesiumAsync::AsyncSystem& asyncSystem, const std::string& verb,
	const std::string& url,
	const std::vector<CesiumAsync::IAssetAccessor::THeader>& headers,
	const std::span<const std::byte>& contentPayload)
{
	if (fileSystem_.hasMountFor(url))
	{
		return readFromFileSystem(asyncSystem, fileSystem_, url);
	}

	return fallbackAssetAccessor_->request(
		asyncSystem, verb, url, headers, contentPayload);
}

void FileSystemAssetAccessor::tick() noexcept
{
	fallbackAssetAccessor_->tick();
}

} // namespace tiles3d