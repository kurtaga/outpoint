#include "tiles3d/detail/FetchAssetAccessor.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <emscripten/fetch.h>

#include <CesiumAsync/AsyncSystem.h>
#include <CesiumAsync/HttpHeaders.h>
#include <CesiumAsync/IAssetRequest.h>
#include <CesiumAsync/IAssetResponse.h>

namespace tiles3d
{

namespace // anonymous
{

class FetchAssetResponse final : public CesiumAsync::IAssetResponse
{
public:
	FetchAssetResponse(std::uint16_t statusCode,
		CesiumAsync::HttpHeaders headers, std::vector<std::byte> data)
		: statusCode_{statusCode},
		  headers_{std::move(headers)},
		  data_{std::move(data)}
	{
		const auto it = headers_.find("content-type");
		if (it != headers_.end())
		{
			contentType_ = it->second;
		}
	}

	[[nodiscard]] std::uint16_t statusCode() const override
	{
		return statusCode_;
	}

	[[nodiscard]] std::string contentType() const override
	{
		return contentType_;
	}

	[[nodiscard]] const CesiumAsync::HttpHeaders& headers() const override
	{
		return headers_;
	}

	[[nodiscard]] std::span<const std::byte> data() const override
	{
		return data_;
	}

private:
	std::uint16_t statusCode_;
	std::string contentType_;
	CesiumAsync::HttpHeaders headers_;
	std::vector<std::byte> data_;
};

class FetchAssetRequest final : public CesiumAsync::IAssetRequest
{
public:
	FetchAssetRequest(std::string method, std::string url,
		std::uint16_t statusCode, CesiumAsync::HttpHeaders responseHeaders,
		std::vector<std::byte> data)
		: method_{std::move(method)},
		  url_{std::move(url)},
		  response_{statusCode, std::move(responseHeaders), std::move(data)}
	{
	}

	const std::string& method() const override { return method_; }

	const std::string& url() const override { return url_; }

	const CesiumAsync::HttpHeaders& headers() const override
	{
		return requestHeaders_;
	}

	const CesiumAsync::IAssetResponse* response() const override
	{
		return &response_;
	}

private:
	std::string method_;
	std::string url_;
	CesiumAsync::HttpHeaders requestHeaders_;
	FetchAssetResponse response_;
};

// Carries everything the async fetch needs across the callback boundary. Owned
// on the heap for the fetch's lifetime; deleted when it completes.
struct FetchContext
{
	CesiumAsync::Promise<std::shared_ptr<CesiumAsync::IAssetRequest>> promise;
	std::string method;
	std::string url;
	// Header strings kept alive; requestHeaders points into these.
	std::vector<std::string> headerStorage;
	std::vector<const char*> requestHeaders; // null-terminated for emscripten
};

CesiumAsync::HttpHeaders parse_response_headers(emscripten_fetch_t* fetch)
{
	CesiumAsync::HttpHeaders headers;

	const std::size_t length =
		emscripten_fetch_get_response_headers_length(fetch);
	if (length == 0)
	{
		return headers;
	}

	std::string raw(length, '\0');
	emscripten_fetch_get_response_headers(fetch, raw.data(), length + 1);

	// Raw form is "Key: Value\r\nKey: Value\r\n".
	std::istringstream stream{raw};
	std::string line;
	while (std::getline(stream, line))
	{
		if (!line.empty() && line.back() == '\r')
		{
			line.pop_back();
		}

		const std::size_t colon = line.find(':');
		if (colon == std::string::npos)
		{
			continue;
		}

		std::string key = line.substr(0, colon);
		std::size_t valueStart = line.find_first_not_of(' ', colon + 1);
		std::string value = valueStart == std::string::npos
			? std::string{}
			: line.substr(valueStart);

		// cesium-native's HttpHeaders compares case-insensitively,
		// so lowercase the key.
		for (char& c : key)
		{
			c = static_cast<char>(std::tolower(c));
		}

		headers.emplace(std::move(key), std::move(value));
	}

	return headers;
}

void resolve_from_fetch(emscripten_fetch_t* fetch)
{
	auto* context = static_cast<FetchContext*>(fetch->userData);

	const auto* begin = reinterpret_cast<const std::byte*>(fetch->data);
	std::vector<std::byte> data(begin, begin + fetch->numBytes);

	context->promise.resolve(
		std::make_shared<FetchAssetRequest>(std::move(context->method),
			std::move(context->url), static_cast<std::uint16_t>(fetch->status),
			parse_response_headers(fetch), std::move(data)));

	emscripten_fetch_close(fetch);
	delete context;
}

void on_fetch_done(emscripten_fetch_t* fetch)
{
	resolve_from_fetch(fetch);
}

CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>> start_fetch(
	const CesiumAsync::AsyncSystem& asyncSystem, std::string method,
	std::string url,
	const std::vector<CesiumAsync::IAssetAccessor::THeader>& headers)
{
	auto promise =
		asyncSystem
			.createPromise<std::shared_ptr<CesiumAsync::IAssetRequest>>();

	auto* context = new FetchContext{
		.promise = promise,
		.method = std::move(method),
		.url = std::move(url),
	};

	// Flatten headers into the null-terminated key,value,...,nullptr array
	// emscripten expects, keeping the backing strings alive in the context.
	context->headerStorage.reserve(headers.size() * 2);
	for (const auto& [key, value] : headers)
	{
		context->headerStorage.push_back(key);
		context->headerStorage.push_back(value);
	}
	context->requestHeaders.reserve(context->headerStorage.size() + 1);
	for (const std::string& header : context->headerStorage)
	{
		context->requestHeaders.push_back(header.c_str());
	}
	context->requestHeaders.push_back(nullptr);

	emscripten_fetch_attr_t attr;
	emscripten_fetch_attr_init(&attr);
	std::strncpy(attr.requestMethod, context->method.c_str(),
		sizeof(attr.requestMethod) - 1);
	attr.attributes = EMSCRIPTEN_FETCH_LOAD_TO_MEMORY;
	attr.requestHeaders = context->requestHeaders.data();
	attr.userData = context;
	attr.onsuccess = &on_fetch_done;
	attr.onerror = &on_fetch_done;

	emscripten_fetch(&attr, context->url.c_str());

	return promise.getFuture();
}

} // anonymous namespace

CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>>
FetchAssetAccessor::get(const CesiumAsync::AsyncSystem& asyncSystem,
	const std::string& url,
	const std::vector<CesiumAsync::IAssetAccessor::THeader>& headers)
{
	return start_fetch(asyncSystem, "GET", url, headers);
}

CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>>
FetchAssetAccessor::request(const CesiumAsync::AsyncSystem& asyncSystem,
	const std::string& verb, const std::string& url,
	const std::vector<CesiumAsync::IAssetAccessor::THeader>& headers,
	const std::span<const std::byte>& /*contentPayload*/)
{
	// TODO: forward contentPayload for PUT/POST once a tileset needs it.
	return start_fetch(asyncSystem, verb, url, headers);
}

void FetchAssetAccessor::tick() noexcept
{
}

} // namespace tiles3d
