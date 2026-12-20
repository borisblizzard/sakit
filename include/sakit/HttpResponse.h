/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_HTTP_RESPONSE_H
#define SAKIT_HTTP_RESPONSE_H

#include <hltypes/henum.h>
#include <hltypes/hmap.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/sakitExport.h"

#define SAKIT_HTTP_RESPONSE_HEADER_ACCESS_CONTROL_ALLOW_ORIGIN "Access-Control-Allow-Origin"
#define SAKIT_HTTP_RESPONSE_HEADER_ACCEPT_PATCH "Accept-Patch"
#define SAKIT_HTTP_RESPONSE_HEADER_ACCEPT_RANGES "Accept-Ranges"
#define SAKIT_HTTP_RESPONSE_HEADER_AGE "Age"
#define SAKIT_HTTP_RESPONSE_HEADER_ALLOW "Allow"
#define SAKIT_HTTP_RESPONSE_HEADER_ALT_SVC "Alt-Svc"
#define SAKIT_HTTP_RESPONSE_HEADER_CACHE_CONTROL "Cache-Control"
#define SAKIT_HTTP_RESPONSE_HEADER_CONNECTION "Connection"
#define SAKIT_HTTP_RESPONSE_HEADER_CONTENT_DISPOSITION "Content-Disposition"
#define SAKIT_HTTP_RESPONSE_HEADER_CONTENT_ENCODING "Content-Encoding"
#define SAKIT_HTTP_RESPONSE_HEADER_CONTENT_LANGUAGE "Content-Language"
#define SAKIT_HTTP_RESPONSE_HEADER_CONTENT_LENGTH "Content-Length"
#define SAKIT_HTTP_RESPONSE_HEADER_CONTENT_LOCATION "Content-Location"
#define SAKIT_HTTP_RESPONSE_HEADER_CONTENT_MD5 "Content-MD5"
#define SAKIT_HTTP_RESPONSE_HEADER_CONTENT_RANGE "Content-Range"
#define SAKIT_HTTP_RESPONSE_HEADER_CONTENT_TYPE "Content-Type"
#define SAKIT_HTTP_RESPONSE_HEADER_DATE "Date"
#define SAKIT_HTTP_RESPONSE_HEADER_E_TAG "ETag"
#define SAKIT_HTTP_RESPONSE_HEADER_EXPIRES "Expires"
#define SAKIT_HTTP_RESPONSE_HEADER_LAST_MODIFIED "Last-Modified"
#define SAKIT_HTTP_RESPONSE_HEADER_LINK "Link"
#define SAKIT_HTTP_RESPONSE_HEADER_LOCATION "Location"
#define SAKIT_HTTP_RESPONSE_HEADER_P3P "P3P"
#define SAKIT_HTTP_RESPONSE_HEADER_PRAGMA "Pragma"
#define SAKIT_HTTP_RESPONSE_HEADER_PROXY_AUTHENTICATE "Proxy-Authenticate"
#define SAKIT_HTTP_RESPONSE_HEADER_PUBLIC_KEY_PINS "Public-Key-Pins"
#define SAKIT_HTTP_RESPONSE_HEADER_REFRESH "Refresh"
#define SAKIT_HTTP_RESPONSE_HEADER_RETRY_AFTER "Retry-After"
#define SAKIT_HTTP_RESPONSE_HEADER_SERVER "Server"
#define SAKIT_HTTP_RESPONSE_HEADER_SET_COOKIE "Set-Cookie"
#define SAKIT_HTTP_RESPONSE_HEADER_STATUS "Status"
#define SAKIT_HTTP_RESPONSE_HEADER_STRICT_TRANSPORT_SECURITY "Strict-Transport-Security"
#define SAKIT_HTTP_RESPONSE_HEADER_TRAILER "Trailer"
#define SAKIT_HTTP_RESPONSE_HEADER_TRANSFER_ENCODING "Transfer-Encoding"
#define SAKIT_HTTP_RESPONSE_HEADER_TSV "TSV"
#define SAKIT_HTTP_RESPONSE_HEADER_UPGRADE "Upgrade"
#define SAKIT_HTTP_RESPONSE_HEADER_VARY "Vary"
#define SAKIT_HTTP_RESPONSE_HEADER_VIA "Via"
#define SAKIT_HTTP_RESPONSE_HEADER_WARNING "Warning"
#define SAKIT_HTTP_RESPONSE_HEADER_WWW_AUTHENTICATE "WWW-Authenticate"
#define SAKIT_HTTP_RESPONSE_HEADER_X_FRAME_OPTIONS "X-Frame-Options"

#define SAKIT_HTTP_DELIMITER "\r\n"

namespace sakit
{
	/// @note What arrived for an HttpRequest. It belongs to the request and is deleted when the callback that gets it returns.
	class sakitExport HttpResponse
	{
	public:
		HL_ENUM_CLASS_PREFIX_DECLARE_LOOSE(sakitExport, Code, 0,
		(
			(Undefined, 0),
			(Continue, 100),
			(SwitchingProtocols, 101),
			(Processing, 102),
			(EarlyHints, 103),
			(Ok, 200),
			(Created, 201),
			(Accepted, 202),
			(NonAuthoritativeInformation, 203),
			(NoContent, 204),
			(ResetContent, 205),
			(PartialContent, 206),
			(MultiStatus, 207),
			(AlreadyReported, 208),
			(ImUsed, 226),
			(MultipleChoices, 300),
			(MovedPermanently, 301),
			(Found, 302),
			(SeeOther, 303),
			(NotModified, 304),
			(UseProxy, 305),
			(TemporaryRedirect, 307),
			(PermanentRedirect, 308),
			(BadRequest, 400),
			(Unauthorized, 401),
			(PaymentRequired, 402),
			(Forbidden, 403),
			(NotFound, 404),
			(MethodNotAllowed, 405),
			(NotAcceptable, 406),
			(ProxyAuthenticationRequired, 407),
			(RequestTimeOut, 408),
			(Conflict, 409),
			(Gone, 410),
			(LengthRequired, 411),
			(PreconditionFailed, 412),
			(RequestEntityTooLarge, 413),
			(RequestUriTooLarge, 414),
			(UnsupportedMediaType, 415),
			(RequestedRangeNotSatisfiable, 416),
			(ExpectationFailed, 417),
			(ImATeapot, 418),
			(MisdirectedRequest, 421),
			(UnprocessableContent, 422),
			(Locked, 423),
			(FailedDependency, 424),
			(TooEarly, 425),
			(UpgradeRequired, 426),
			(PreconditionRequired, 428),
			(TooManyRequests, 429),
			(RequestHeaderFieldsTooLarge, 431),
			(UnavailableForLegalReasons, 451),
			(InternalServerError, 500),
			(NotImplemented, 501),
			(BadGateway, 502),
			(ServiceUnavailable, 503),
			(GatewayTimeOut, 504),
			(HttpVersionNotSupported, 505),
			(VariantAlsoNegotiates, 506),
			(InsufficientStorage, 507),
			(LoopDetected, 508),
			(NotExtended, 510),
			(NetworkAuthenticationRequired, 511)
		));

		/// @note The status as the server sent it, also one that Code does not list.
		int statusCode = 0;
		/// @note The reason phrase of the server on Windows and Android, the system's text for the status on Apple.
		hstr statusMessage;
		/// @note A header that the server sent several times has its values joined with commas. The platforms spell some names their own way.
		hmap<hstr, hstr> headers;
		hstream body;

		/// @return Code::Undefined for a status that Code does not list.
		Code getCode() const;

	};

}
#endif
