/// @file
///
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_PLATFORM_HTTP_H
#define SAKIT_PLATFORM_HTTP_H

#include <functional>
#include <mutex>

#include <hltypes/hmap.h>
#include <hltypes/hstring.h>
#include <hltypes/hurl.h>

#include "sakit/HttpRequest.h"
#include "sakit/HttpResponse.h"

namespace sakit
{
	class PlatformHttp
	{
	public:
		/// @note What a backend keeps for one request beyond the request itself. It is deleted with the request.
		class Session
		{
		public:
			Session();
			virtual ~Session();

		};

		/// @note What the backend executes for one HttpRequest, made by run(). The backend uses it until its call of finish(), and
		/// update() deletes it with its HttpRequest after that. When destroy() has deleted the HttpRequest before, finish() deletes it.
		class Request
		{
		public:
			friend class PlatformHttp;

			HttpRequest::Method method = HttpRequest::Method::Get;
			/// @note The name of the method in upper case, as the request line has it.
			hstr methodName;
			hurl url;
			/// @note The URL without its fragment, as a whole and as the target of the request line.
			hstr absoluteUrl;
			hstr target;
			/// @note The headers of the caller with those that sakit adds.
			hmap<hstr, hstr> headers;
			hstr body;
			float timeout = 0.0f;
			bool keepAlive = false;
			bool gzip = false;
			/// @note The backend reports each piece of the body that was sent.
			bool reportUploadProgress = false;
			/// @note Filled by the backend; nothing else touches it before finish().
			HttpResponse response;
			/// @note A session of this request alone, for a backend that needs one.
			Session* session = nullptr;

			Request();
			~Request();

			/// @note The function makes the platform stop, it is called when the request is canceled. Remove it with nullptr before
			/// freeing what it uses.
			/// @return False if the request is canceled already, it must not be started then.
			bool setCancelFunction(std::function<void()> function);
			void reportUpload(int64_t sentSize, int64_t bodySize);
			/// @note The headers of the response have arrived, the size is -1 when it is not known.
			void reportHeaders(int64_t expectedSize);
			void reportDownload(int64_t receivedSize);
			/// @note The backend's last call for the request, an empty error means that the response is complete. The request can be
			/// gone when this returns.
			void finish(chstr error);

		protected:
			int64_t id = 0LL;
			std::mutex mutex;
			/// @note The request of the caller, which only the thread of update() uses.
			HttpRequest* httpRequest = nullptr;
			bool canceled = false;
			bool finished = false;
			/// @note The HttpRequest is gone, finish() deletes the request.
			bool orphaned = false;
			hstr error;
			int64_t sentSize = 0LL;
			int64_t bodySize = 0LL;
			int64_t receivedSize = -1LL;
			int64_t expectedSize = -1LL;
			/// @note What the progress callbacks got last, only used by the thread of update().
			int64_t reportedSentSize = 0LL;
			int64_t reportedReceivedSize = -1LL;
			int64_t reportedExpectedSize = -1LL;
			std::function<void()> cancelFunction = nullptr;

			bool _isCanceled();
			/// @note The caller holds the mutex.
			void _cancel();

		};

		static void platformInit();
		static void platformDestroy();

		/// @note Takes the request over.
		static int64_t run(HttpRequest* httpRequest);
		static bool cancel(int64_t id);
		/// @note Calls the callbacks of the requests and deletes the requests that have ended.
		static void update();
		/// @note Deletes every request, none of them calls a callback anymore.
		static void destroy();

	protected:
		/// @note Every backend defines it. The backend calls finish() for the request exactly once, also when it cannot start it.
		static void _start(Request* request);

		static void _updateRequest(Request* request);
		static hmap<hstr, hstr> _makeHeaders(const HttpRequest* httpRequest);
		static bool _hasHeader(const hmap<hstr, hstr>& headers, chstr name);
		static void _removeHeader(hmap<hstr, hstr>& headers, chstr name);
		static hstr _removeFragment(chstr url);

	};

}
#endif
