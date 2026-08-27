#pragma once

#include <span>
#include <string>
#include <vector>

#include <CesiumAsync/IAssetAccessor.h>
#include <CesiumAsync/IAssetRequest.h>

// Forward declaration.
namespace CesiumAsync
{

class AsyncSystem;

} // namespace CesiumAsync

namespace tiles3d
{

// Replaces CesiumCurl::CurlAssetAccessor on the web,
// where libcurl is unavailable.
class FetchAssetAccessor final : public CesiumAsync::IAssetAccessor
{
public:
	CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>>
	get(const CesiumAsync::AsyncSystem& asyncSystem,
		const std::string& url,
		const std::vector<THeader>& headers = {}) override;

	CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>> request(
		const CesiumAsync::AsyncSystem& asyncSystem, const std::string& verb,
		const std::string& url,
		const std::vector<THeader>& headers = {},
		const std::span<const std::byte>& contentPayload = {}) override;

	void tick() noexcept override;
};

} // namespace tiles3d