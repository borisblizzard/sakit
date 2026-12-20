/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_HTTP_REQUEST_H
#define SAKIT_HTTP_REQUEST_H

#include <functional>

#include <hltypes/henum.h>
#include <hltypes/hmap.h>
#include <hltypes/hstring.h>
#include <hltypes/hurl.h>

#include "sakit/sakitExport.h"

#define SAKIT_HTTP_REQUEST_HEADER_ACCEPT "Accept"
#define SAKIT_HTTP_REQUEST_HEADER_ACCEPT_CHARSET "Accept-Charset"
#define SAKIT_HTTP_REQUEST_HEADER_ACCEPT_ENCODING "Accept-Encoding"
#define SAKIT_HTTP_REQUEST_HEADER_ACCEPT_LANGUAGE "Accept-Language"
#define SAKIT_HTTP_REQUEST_HEADER_ACCEPT_DATETIME "Accept-Datetime"
#define SAKIT_HTTP_REQUEST_HEADER_AUTHORIZATION "Authorization"
#define SAKIT_HTTP_REQUEST_HEADER_CACHE_CONTROL "Cache-Control"
#define SAKIT_HTTP_REQUEST_HEADER_CONNECTION "Connection"
#define SAKIT_HTTP_REQUEST_HEADER_COOKIE "Cookie"
#define SAKIT_HTTP_REQUEST_HEADER_CONTENT_LENGTH "Content-Length"
#define SAKIT_HTTP_REQUEST_HEADER_CONTENT_MD5 "Content-MD5"
#define SAKIT_HTTP_REQUEST_HEADER_CONTENT_TYPE "Content-Type"
#define SAKIT_HTTP_REQUEST_HEADER_DATE "Date"
#define SAKIT_HTTP_REQUEST_HEADER_EXPECT "Expect"
#define SAKIT_HTTP_REQUEST_HEADER_FORWARDED "Forwarded"
#define SAKIT_HTTP_REQUEST_HEADER_FROM "From"
#define SAKIT_HTTP_REQUEST_HEADER_HOST "Host"
#define SAKIT_HTTP_REQUEST_HEADER_IF_MATCH "If-Match"
#define SAKIT_HTTP_REQUEST_HEADER_IF_MODIFIED_SINCE "If-Modified-Since"
#define SAKIT_HTTP_REQUEST_HEADER_IF_NONE_MATCH "If-None-Match"
#define SAKIT_HTTP_REQUEST_HEADER_IF_RANGE "If-Range"
#define SAKIT_HTTP_REQUEST_HEADER_IF_UNMODIFIED_SINCE "If-Unmodified-Since"
#define SAKIT_HTTP_REQUEST_HEADER_MAX_FORWARDS "Max-Forwards"
#define SAKIT_HTTP_REQUEST_HEADER_ORIGIN "Origin"
#define SAKIT_HTTP_REQUEST_HEADER_PRAGMA "Pragma"
#define SAKIT_HTTP_REQUEST_HEADER_PROXY_AUTHORIZATION "Proxy-Authorization"
#define SAKIT_HTTP_REQUEST_HEADER_RANGE "Range"
#define SAKIT_HTTP_REQUEST_HEADER_REFERER "Referer"
#define SAKIT_HTTP_REQUEST_HEADER_TE "TE"
#define SAKIT_HTTP_REQUEST_HEADER_USER_AGENT "User-Agent"
#define SAKIT_HTTP_REQUEST_HEADER_UPGRADE "Upgrade"
#define SAKIT_HTTP_REQUEST_HEADER_VIA "Via"
#define SAKIT_HTTP_REQUEST_HEADER_WARNING "Warning"

namespace sakit
{
	class HttpResponse;
	class PlatformHttp;

	/// @note Made with new, set up through its members and handed to sakit with run(): from then on it belongs to sakit, which
	/// deletes it after its last callback. The callbacks are called from sakit::update(). After run() it is neither changed nor
	/// deleted by the caller.
	class sakitExport HttpRequest
	{
	public:
		friend class PlatformHttp;

		HL_ENUM_CLASS_PREFIX_DECLARE(sakitExport, Method,
		(
			Get,
			Head,
			Post,
			Put,
			Delete,
			Connect,
			Trace,
			Options,
			Patch
		));

		Method method = Method::Get;
		/// @note Sent with its query for every method; the fragment is not sent.
		hurl url;
		/// @note Sent as they are. Unless they are given, sakit adds Accept and Accept-Encoding (gzip or identity), and without
		/// keepAlive it sets Connection: close. Names are compared without regard to case.
		hmap<hstr, hstr> headers;
		hstr body;
		/// @note Seconds, the longest time that the request may go on without progress; it does not limit the whole request.
		/// Starts as sakit::getGlobalTimeout(), 0 leaves it to the platform.
		float timeout = 0.0f;
		/// @note The connection may stay open for later requests to the same server.
		bool keepAlive = false;
		/// @note Asks for a body compressed with gzip, which arrives decompressed and without the Content-Encoding and
		/// Content-Length of the compressed one.
		bool gzip = false;
		/// @note A response arrived, with whatever status: 404 and 500 as well.
		std::function<void(HttpResponse* response)> onCompleted = nullptr;
		/// @note No complete response arrived: the server could not be reached, the connection broke or the time ran out. The
		/// error is never empty.
		std::function<void(chstr error)> onFailed = nullptr;
		/// @note The bytes of the body that have arrived; expectedSize is -1 when the server did not announce the size.
		std::function<void(int64_t receivedSize, int64_t expectedSize)> onDownloadProgress = nullptr;
		/// @note The bytes of the body that have been sent. Windows and Android then hand the body to the platform in pieces,
		/// and Android's connection cannot send it again by itself.
		std::function<void(int64_t sentSize, int64_t bodySize)> onUploadProgress = nullptr;

		HttpRequest(const Method& method, const hurl& url);
		~HttpRequest();

		/// @note Exactly one of onCompleted and onFailed follows, unless the request is canceled. Several progress reports that
		/// arrive between two calls of sakit::update() are passed on as one.
		/// @return The ID that cancel() takes, 0 if sakit is not initialized: the request is deleted then.
		int64_t run();

		/// @note Called on the thread that calls sakit::update(), no callback of the request comes after it.
		/// @return False if no such request runs: it has ended, or it was canceled before.
		static bool cancel(int64_t id);

	protected:
		int64_t id = 0LL;

	private:
		HttpRequest(const HttpRequest& other) = delete;
		HttpRequest& operator=(const HttpRequest& other) = delete;

	};

}
#endif
