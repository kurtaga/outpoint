#pragma once

#include "rrc/Registry.hpp"
#include "core/ThreadPool.hpp"
#include "core/ThreadQueue.hpp"
#include "renderer/VramCache.hpp"

namespace app
{
    struct StreamRequest
    {
        rrc::ResourceHandle<void> resource; // type-erased resource handle
        std::function<void(rrc::Registry&, renderer::VramCache&)> action;
        std::function<void()> onComplete;
        std::function<void()> onError;
    };

	struct StreamRequestQueue
	{
        std::queue<StreamRequest> requests;

        void push(const StreamRequest& request)
        {
			requests.push(request);
        }

        std::optional<StreamRequest> pop()
        {
            if (empty())
            {
                return std::nullopt;
            }

            StreamRequest request = requests.front();
            requests.pop();

            return request;
        }

        // Accessors
        bool empty() const
        {
            return requests.empty();
        }
	};

	class Streamer
	{
	public:
		Streamer(rrc::Registry& rrc, core::ThreadPool& threadPool,
            core::ThreadQueue& mainThreadQueue, renderer::VramCache& vramCache)
			: rrc_(rrc), threadPool_(threadPool),
            mainThreadQueue_(mainThreadQueue), vramCache_(vramCache)
		{
		}

		void process(StreamRequestQueue& requestQueue)
		{
            while (auto requestOpt = requestQueue.pop()) // if nullopt (empty), while loop ends
            {
                if (!requestOpt)
                {
                    break;
                }

                StreamRequest request = *requestOpt;

                // Process each request in a separate thread
                threadPool_.enqueue(
                    [this, request]()
                    {
                        try
                        {
                            request.action(rrc_, vramCache_);
                            mainThreadQueue_.enqueue(
                                [request]()
                                {
                                    if (request.onComplete)
                                    {
                                        request.onComplete();
                                    }
                                }
                            );
                        }
                        catch (...)
                        {
                            mainThreadQueue_.enqueue(
                                [request]()
                                {
                                    if (request.onError)
                                    {
                                        request.onError();
                                    }
                                }
                            );
                        }
                    }
                );
            }
		}

	private:
        rrc::Registry& rrc_;
		core::ThreadPool& threadPool_;
		core::ThreadQueue& mainThreadQueue_;
		renderer::VramCache& vramCache_;
	};
}