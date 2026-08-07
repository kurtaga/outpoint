#pragma once

#include <CesiumAsync/IAssetAccessor.h>
#include <CesiumAsync/IAssetRequest.h>

#include "core/FileSystem.hpp"

// Forward declaration.
namespace CesiumAsync
{

class AsyncSystem;

} // namespace CesiumAsync

namespace tiles3d
{

class FileSystemAssetAccessor : public CesiumAsync::IAssetAccessor
{
public:
	FileSystemAssetAccessor(
		const std::shared_ptr<CesiumAsync::IAssetAccessor>&
		fallbackAssetAccessor, core::FileSystem& fileSystem)
		: fallbackAssetAccessor_{ fallbackAssetAccessor },
		fileSystem_{ fileSystem }
	{
	}

	CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>>
	get(const CesiumAsync::AsyncSystem& asyncSystem,
		const std::string& url,
		const std::vector<THeader>& headers = {}) override;

	CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>> request(
		const CesiumAsync::AsyncSystem& asyncSystem, const std::string& verb,
		const std::string& url,
		const std::vector<THeader>& headers = std::vector<THeader>(),
		const std::span<const std::byte>& contentPayload = {}) override;

	void tick() noexcept override;

private:
	std::shared_ptr<CesiumAsync::IAssetAccessor> fallbackAssetAccessor_;
	core::FileSystem& fileSystem_;
};

} // namespace tiles3d