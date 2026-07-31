#ifdef __EMSCRIPTEN__

#include "tiles3d/detail/FetchAssetAccessor.hpp"

#include <cstring>
#include <utility>

#include <emscripten/fetch.h>

#include <CesiumAsync/AsyncSystem.h>
#include <CesiumAsync/HttpHeaders.h>
#include <CesiumAsync/IAssetRequest.h>
#include <CesiumAsync/IAssetResponse.h>

namespace tiles3d
{

namespace // anonymous
{


class FetchResponse final : public CesiumAsync::IAssetResponse
{
public:
	FetchResponse(uint16_t status, std::string contentType,
		CesiumAsync::HttpHeaders headers, std::vector<std::byte> data)
		: status_(status), contentType_(std::move(contentType)),
		headers_(std::move(headers)), data_(std::move(data))
	{
	}

	uint16_t statusCode() const override { return status_; }
	std::string contentType() const override { return contentType_; }
	const CesiumAsync::HttpHeaders& headers() const override { return headers_; }
	std::span<const std::byte> data() const override { return data_; }

private:
	uint16_t status_;
	std::string contentType_;
	CesiumAsync::HttpHeaders headers_;
	std::vector<std::byte> data_;
};

class FetchRequest final : public CesiumAsync::IAssetRequest
{
public:
	FetchRequest(std::string method, std::string url,
		CesiumAsync::HttpHeaders headers,
		std::unique_ptr<FetchResponse> response)
		: method_(std::move(method)), url_(std::move(url)),
		headers_(std::move(headers)), response_(std::move(response))
	{
	}

	const std::string& method() const override { return method_; }
	const std::string& url() const override { return url_; }
	const CesiumAsync::HttpHeaders& headers() const override { return headers_; }
	const CesiumAsync::IAssetResponse* response() const override
	{
		return response_.get();
	}

private:
	std::string method_;
	std::string url_;
	CesiumAsync::HttpHeaders headers_;
	std::unique_ptr<FetchResponse> response_;
};

// Runs on a cesium worker thread (AsyncSystem::runInWorkerThread), so a
// synchronous fetch is allowed. Blocks the worker until the request completes.
std::shared_ptr<CesiumAsync::IAssetRequest> do_fetch(
	const std::string& verb, const std::string& url,
	const std::vector<CesiumAsync::IAssetAccessor::THeader>& headers,
	const std::vector<std::byte>& body)
{
	emscripten_fetch_attr_t attr;
	emscripten_fetch_attr_init(&attr);
	std::strncpy(attr.requestMethod, verb.c_str(),
		sizeof(attr.requestMethod) - 1);
	attr.attributes =
		EMSCRIPTEN_FETCH_LOAD_TO_MEMORY | EMSCRIPTEN_FETCH_SYNCHRONOUS;

	// emscripten wants a null-terminated flat array: key, value, key, value, 0.
	std::vector<const char*> headerArray;
	headerArray.reserve(headers.size() * 2 + 1);
	for (const auto& [key, value] : headers)
	{
		headerArray.push_back(key.c_str());
		headerArray.push_back(value.c_str());
	}
	headerArray.push_back(nullptr);
	attr.requestHeaders = headerArray.data();

	if (!body.empty())
	{
		attr.requestData = reinterpret_cast<const char*>(body.data());
		attr.requestDataSize = body.size();
	}

	emscripten_fetch_t* fetch = emscripten_fetch(&attr, url.c_str());

	uint16_t status = 0;
	std::string contentType;
	std::vector<std::byte> data;
	CesiumAsync::HttpHeaders responseHeaders;

	if (fetch)
	{
		status = static_cast<uint16_t>(fetch->status);

		if (fetch->numBytes > 0 && fetch->data)
		{
			data.resize(static_cast<size_t>(fetch->numBytes));
			std::memcpy(data.data(), fetch->data,
				static_cast<size_t>(fetch->numBytes));
		}

		const size_t headersLength =
			emscripten_fetch_get_response_headers_length(fetch);
		if (headersLength > 0)
		{
			std::string raw(headersLength + 1, '\0');
			emscripten_fetch_get_response_headers(fetch, raw.data(), raw.size());

			size_t pos = 0;
			while (pos < raw.size())
			{
				const size_t eol = raw.find("\r\n", pos);
				if (eol == std::string::npos)
				{
					break;
				}
				const std::string line = raw.substr(pos, eol - pos);
				pos = eol + 2;

				const size_t colon = line.find(':');
				if (colon == std::string::npos)
				{
					continue;
				}
				std::string key = line.substr(0, colon);
				const size_t valueStart = line.find_first_not_of(' ', colon + 1);
				std::string value = valueStart == std::string::npos
					? std::string{}
					: line.substr(valueStart);
				responseHeaders.insert_or_assign(key, value);
			}

			const auto it = responseHeaders.find("content-type");
			if (it != responseHeaders.end())
			{
				contentType = it->second;
			}
		}

		emscripten_fetch_close(fetch);
	}

	CesiumAsync::HttpHeaders requestHeaders;
	for (const auto& [key, value] : headers)
	{
		requestHeaders.insert_or_assign(key, value);
	}

	auto response = std::make_unique<FetchResponse>(status, std::move(contentType),
		std::move(responseHeaders), std::move(data));

	return std::make_shared<FetchRequest>(verb, url, std::move(requestHeaders),
		std::move(response));
}

} // anonymous namespace

CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>>
FetchAssetAccessor::get(const CesiumAsync::AsyncSystem& asyncSystem,
	const std::string& url, const std::vector<THeader>& headers)
{
	return asyncSystem.runInWorkerThread(
		[url, headers]() { return do_fetch("GET", url, headers, {}); });
}

CesiumAsync::Future<std::shared_ptr<CesiumAsync::IAssetRequest>>
FetchAssetAccessor::request(const CesiumAsync::AsyncSystem& asyncSystem,
	const std::string& verb, const std::string& url,
	const std::vector<THeader>& headers,
	const std::span<const std::byte>& contentPayload)
{
	std::vector<std::byte> body(contentPayload.begin(), contentPayload.end());
	return asyncSystem.runInWorkerThread(
		[verb, url, headers, body = std::move(body)]()
		{
			return do_fetch(verb, url, headers, body);
		});
}

} // namespace tiles3d

#endif // __EMSCRIPTEN__
