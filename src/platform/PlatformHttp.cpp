/// @file
///
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <mutex>

#include <hltypes/harray.h>
#include <hltypes/hlog.h>
#include <hltypes/hmap.h>
#include <hltypes/hstring.h>

#include "sakit/HttpRequest.h"
#include "sakit/HttpResponse.h"
#include "sakit/sakit.h"

#include "platform/PlatformHttp.h"

namespace sakit
{
	// every request that runs, by its ID
	static std::mutex requestsMutex;
	static hmap<int64_t, PlatformHttp::Request*> requests;
	static int64_t lastRequestId = 0LL;

	PlatformHttp::Session::Session()
	{
	}

	PlatformHttp::Session::~Session()
	{
	}

	PlatformHttp::Request::Request()
	{
	}

	PlatformHttp::Request::~Request()
	{
		delete this->httpRequest;
		delete this->session;
	}

	bool PlatformHttp::Request::setCancelFunction(std::function<void()> function)
	{
		std::scoped_lock lock(this->mutex);
		if (this->canceled && function != nullptr)
		{
			return false;
		}
		this->cancelFunction = function;
		return true;
	}

	void PlatformHttp::Request::reportUpload(int64_t sentSize, int64_t bodySize)
	{
		std::scoped_lock lock(this->mutex);
		this->sentSize = sentSize;
		this->bodySize = bodySize;
	}

	void PlatformHttp::Request::reportHeaders(int64_t expectedSize)
	{
		std::scoped_lock lock(this->mutex);
		this->receivedSize = 0LL;
		this->expectedSize = expectedSize;
	}

	void PlatformHttp::Request::reportDownload(int64_t receivedSize)
	{
		std::scoped_lock lock(this->mutex);
		this->receivedSize = receivedSize;
	}

	void PlatformHttp::Request::finish(chstr error)
	{
		bool orphaned = false;
		{
			std::scoped_lock lock(this->mutex);
			this->error = error;
			this->finished = true;
			orphaned = this->orphaned;
		}
		if (orphaned)
		{
			delete this;
		}
	}

	bool PlatformHttp::Request::_isCanceled()
	{
		std::scoped_lock lock(this->mutex);
		return this->canceled;
	}

	void PlatformHttp::Request::_cancel()
	{
		if (!this->canceled)
		{
			this->canceled = true;
			// the platform is done with a request that has finished
			if (!this->finished && this->cancelFunction != nullptr)
			{
				this->cancelFunction();
			}
		}
	}

	int64_t PlatformHttp::run(HttpRequest* httpRequest)
	{
		if (!sakit::isInitialized())
		{
			hlog::error(logTag, "Cannot run request, SAKit is not initialized!");
			delete httpRequest;
			return 0LL;
		}
		if (httpRequest->id != 0LL)
		{
			hlog::error(logTag, "Cannot run request, it is running already!");
			return httpRequest->id;
		}
		Request* request = new Request();
		request->httpRequest = httpRequest;
		request->method = httpRequest->method;
		request->methodName = httpRequest->method.getName().upperCased();
		request->url = httpRequest->url;
		request->absoluteUrl = PlatformHttp::_removeFragment(httpRequest->url.toString());
		request->target = PlatformHttp::_removeFragment(httpRequest->url.toString(false, true));
		request->headers = PlatformHttp::_makeHeaders(httpRequest);
		request->body = httpRequest->body;
		request->bodySize = (int64_t)httpRequest->body.size();
		request->timeout = httpRequest->timeout;
		request->keepAlive = httpRequest->keepAlive;
		request->gzip = httpRequest->gzip;
		request->reportUploadProgress = (httpRequest->onUploadProgress != nullptr && request->bodySize > 0LL);
		int64_t id = 0LL;
		{
			std::scoped_lock lock(requestsMutex);
			lastRequestId++;
			id = lastRequestId;
			request->id = id;
			httpRequest->id = id;
			requests[id] = request;
		}
		// the request can be gone when the backend has started it
		if (!request->url.isValid())
		{
			request->finish("Cannot execute, URL is not valid!");
		}
		else
		{
			PlatformHttp::_start(request);
		}
		return id;
	}

	bool PlatformHttp::cancel(int64_t id)
	{
		std::scoped_lock lock(requestsMutex);
		Request* request = requests.tryGet(id, nullptr);
		if (request == nullptr)
		{
			return false;
		}
		std::scoped_lock requestLock(request->mutex);
		if (request->canceled)
		{
			return false;
		}
		request->_cancel();
		return true;
	}

	void PlatformHttp::update()
	{
		harray<Request*> current;
		{
			std::scoped_lock lock(requestsMutex);
			current = requests.values();
		}
		// only update() and destroy() delete requests, so a callback cannot remove one that is still to come in this loop
		for (Request* request : current)
		{
			PlatformHttp::_updateRequest(request);
		}
	}

	void PlatformHttp::destroy()
	{
		harray<Request*> remaining;
		{
			std::scoped_lock lock(requestsMutex);
			remaining = requests.values();
			requests.clear();
		}
		for (Request* request : remaining)
		{
			delete request->httpRequest;
			request->httpRequest = nullptr;
			bool finished = false;
			{
				std::scoped_lock lock(request->mutex);
				request->_cancel();
				finished = request->finished;
				request->orphaned = !finished;
			}
			// a request that the backend still uses is deleted by its finish()
			if (finished)
			{
				delete request;
			}
		}
	}

	void PlatformHttp::_updateRequest(Request* request)
	{
		bool finished = false;
		int64_t sentSize = 0LL;
		int64_t bodySize = 0LL;
		int64_t receivedSize = -1LL;
		int64_t expectedSize = -1LL;
		{
			std::scoped_lock lock(request->mutex);
			finished = request->finished;
			sentSize = request->sentSize;
			bodySize = request->bodySize;
			receivedSize = request->receivedSize;
			expectedSize = request->expectedSize;
		}
		HttpRequest* httpRequest = request->httpRequest;
		// a callback can cancel the request, then nothing else of it may be called
		if (httpRequest->onUploadProgress != nullptr && sentSize > request->reportedSentSize && !request->_isCanceled())
		{
			request->reportedSentSize = sentSize;
			httpRequest->onUploadProgress(sentSize, bodySize);
		}
		if (httpRequest->onDownloadProgress != nullptr && receivedSize >= 0LL && (receivedSize != request->reportedReceivedSize ||
			expectedSize != request->reportedExpectedSize) && !request->_isCanceled())
		{
			request->reportedReceivedSize = receivedSize;
			request->reportedExpectedSize = expectedSize;
			httpRequest->onDownloadProgress(receivedSize, expectedSize);
		}
		if (!finished)
		{
			return;
		}
		{
			std::scoped_lock lock(requestsMutex);
			requests.removeKey(request->id);
		}
		if (!request->_isCanceled())
		{
			if (request->error == "")
			{
				if (httpRequest->onCompleted != nullptr)
				{
					request->response.body.rewind();
					httpRequest->onCompleted(&request->response);
				}
			}
			else if (httpRequest->onFailed != nullptr)
			{
				httpRequest->onFailed(request->error);
			}
		}
		delete request;
	}

	hmap<hstr, hstr> PlatformHttp::_makeHeaders(const HttpRequest* httpRequest)
	{
		hmap<hstr, hstr> result = httpRequest->headers;
		if (!PlatformHttp::_hasHeader(result, SAKIT_HTTP_REQUEST_HEADER_ACCEPT))
		{
			result[SAKIT_HTTP_REQUEST_HEADER_ACCEPT] = "*/*";
		}
		// without it the platforms ask for compressed data themselves, and Android decompresses it without telling
		if (!PlatformHttp::_hasHeader(result, SAKIT_HTTP_REQUEST_HEADER_ACCEPT_ENCODING))
		{
			result[SAKIT_HTTP_REQUEST_HEADER_ACCEPT_ENCODING] = (httpRequest->gzip ? "gzip" : "identity");
		}
		if (!httpRequest->keepAlive)
		{
			PlatformHttp::_removeHeader(result, SAKIT_HTTP_REQUEST_HEADER_CONNECTION);
			result[SAKIT_HTTP_REQUEST_HEADER_CONNECTION] = "close";
		}
		return result;
	}

	bool PlatformHttp::_hasHeader(const hmap<hstr, hstr>& headers, chstr name)
	{
		hstr lowerName = name.lowerCased();
		for (auto const& [key, value] : headers)
		{
			if (key.lowerCased() == lowerName)
			{
				return true;
			}
		}
		return false;
	}

	void PlatformHttp::_removeHeader(hmap<hstr, hstr>& headers, chstr name)
	{
		hstr lowerName = name.lowerCased();
		harray<hstr> keys = headers.keys();
		for (const hstr& key : keys)
		{
			if (key.lowerCased() == lowerName)
			{
				headers.removeKey(key);
			}
		}
	}

	hstr PlatformHttp::_removeFragment(chstr url)
	{
		// hurl encodes a # in the path and in the query, the first one starts the fragment
		int index = url.indexOf('#');
		return (index >= 0 ? url(0, index) : url);
	}

}
