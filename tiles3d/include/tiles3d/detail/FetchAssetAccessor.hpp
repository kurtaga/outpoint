#pragma once

#ifdef __EMSCRIPTEN__

#include <memory>
#include <span>
#include <string>
#include <vector>

#include <CesiumAsync/IAssetAccessor.h>

namespace tiles3d
{

// A CesiumAsync::IAssetAccessor backed by the browser's Fetch API
// (emscripten_fetch), used on web in place of CesiumCurl (curl isn't built for
// wasm). Requests run on cesium's worker threads via AsyncSystem, where a
// synchronous emscripten_fetch is legal (it would be illegal on the main
// thread). The executable must be linked with -sFETCH.
class FetchAssetAccessor final : public CesiumAsync::IAssetAccessor
{
public:
	CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>> get(
		const CesiumAsync::AsyncSystem& asyncSystem, const std::string& url,
		const std::vector<THeader>& headers = {}) override;

	CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>> request(
		const CesiumAsync::AsyncSystem& asyncSystem, const std::string& verb,
		const std::string& url, const std::vector<THeader>& headers = {},
		const std::span<const std::byte>& contentPayload = {}) override;

	void tick() noexcept override {}
};

} // namespace tiles3d

#endif // __EMSCRIPTEN__
