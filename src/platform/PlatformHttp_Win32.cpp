/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifdef _WIN32
#define __HL_INCLUDE_PLATFORM_HEADERS
#include <hltypes/hplatform.h>
#include <condition_variable>
#include <mutex>
#include <winhttp.h>

#include <hltypes/harray.h>
#include <hltypes/hlog.h>
#include <hltypes/hstring.h>
#include <hltypes/htask.h>
#include <hltypes/hthread.h>

#include "sakit/HttpResponse.h"
#include "sakit/sakit.h"

#include "platform/PlatformHttp.h"

#define READ_CHUNK (1024 * 16) // 16kB should be enough
#define WRITE_CHUNK (1024 * 16)
#define CLOSE_TIMEOUT 10000 // milliseconds
#define DESTROY_TIMEOUT 5000 // milliseconds

namespace sakit
{
	// the threads of the requests that are still running
	static std::mutex threadsMutex;
	static std::condition_variable threadsVariable;
	static int threadCount = 0;
	// WinHttp keeps the connections of a session open for its next requests to the same server, all requests use one session
	static std::mutex sessionMutex;
	static HINTERNET sessionHandle = nullptr;

	// what the status callback reports about the WinHttp call that is in progress
	class _Operation
	{
	public:
		HANDLE completedEvent = nullptr;
		HANDLE progressEvent = nullptr;
		HANDLE closedEvent = nullptr;
		DWORD status = 0;
		DWORD error = 0;
		DWORD size = 0;
		// WinHttp opens a new connection for the request, it uses one that was kept open otherwise
		bool connecting = false;
	};

	void PlatformHttp::platformInit()
	{
	}

	void PlatformHttp::platformDestroy()
	{
		// the threads of the requests use what is destroyed after the library, they have to be gone first
		bool threadsDone = false;
		{
			std::unique_lock lock(threadsMutex);
			threadsDone = threadsVariable.wait_for(lock, std::chrono::milliseconds(DESTROY_TIMEOUT), [] { return (threadCount == 0); });
		}
		// a thread that is still running uses the session
		std::scoped_lock lock(sessionMutex);
		if (threadsDone && sessionHandle != nullptr)
		{
			WinHttpCloseHandle(sessionHandle);
			sessionHandle = nullptr;
		}
	}

	inline hstr _getLastErrorMessage()
	{
		DWORD dwError = GetLastError();
		LPWSTR wErrorText = nullptr;
		HMODULE hWinHttp = GetModuleHandle(L"winhttp.dll");
		DWORD dwFlags = FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS;
		if (hWinHttp != nullptr)
		{
			dwFlags |= FORMAT_MESSAGE_FROM_HMODULE;
		}
		DWORD dwResult = FormatMessageW(dwFlags, hWinHttp, dwError, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPWSTR)&wErrorText, 0, nullptr);
		if (dwResult > 0 && wErrorText != nullptr)
		{
			hstr message = hstr::fromUnicode(wErrorText);
			int index = message.rindexNotOfAny("\r\n ");
			// remove trailing \r\n that FormatMessage() can add
			if (index >= 0 && index < message.size() - 1)
			{
				message = message(0, index + 1);
			}
			LocalFree(wErrorText); // FormatMessage() allocates with LocalAlloc()
			return message;
		}
		return ("Unknown Error Code: " + hstr((int)dwError));
	}

	// opened with the first request, the last error is set if that fails
	inline HINTERNET _openSession()
	{
		std::scoped_lock lock(sessionMutex);
		if (sessionHandle == nullptr)
		{
			sessionHandle = WinHttpOpen(nullptr, WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, WINHTTP_FLAG_ASYNC);
		}
		return sessionHandle;
	}

	// the text of a header that WinHttp knows by an index, empty if the response has none
	inline hstr _queryHeader(HINTERNET hRequest, DWORD dwInfoLevel)
	{
		DWORD dwSize = 0;
		WinHttpQueryHeaders(hRequest, dwInfoLevel, WINHTTP_HEADER_NAME_BY_INDEX, nullptr, &dwSize, WINHTTP_NO_HEADER_INDEX);
		if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || dwSize == 0)
		{
			return "";
		}
		// the size is in bytes
		harray<wchar_t> wChars(L'\0', (int)(dwSize / sizeof(wchar_t)) + 1);
		if (!WinHttpQueryHeaders(hRequest, dwInfoLevel, WINHTTP_HEADER_NAME_BY_INDEX, &wChars[0], &dwSize, WINHTTP_NO_HEADER_INDEX))
		{
			return "";
		}
		return hstr::fromUnicode(&wChars[0]);
	}

	static void CALLBACK _statusCallback(HINTERNET hInternet, DWORD_PTR dwContext, DWORD dwInternetStatus, LPVOID lpvStatusInformation, DWORD dwStatusInformationLength)
	{
		_Operation* operation = (_Operation*)dwContext;
		if (operation == nullptr)
		{
			return;
		}
		switch (dwInternetStatus)
		{
		case WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE:
		case WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE:
			operation->status = dwInternetStatus;
			SetEvent(operation->completedEvent);
			break;
		case WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE:
		case WINHTTP_CALLBACK_STATUS_WRITE_COMPLETE:
			operation->status = dwInternetStatus;
			operation->size = *((DWORD*)lpvStatusInformation);
			SetEvent(operation->completedEvent);
			break;
		case WINHTTP_CALLBACK_STATUS_READ_COMPLETE:
			operation->status = dwInternetStatus;
			operation->size = dwStatusInformationLength;
			SetEvent(operation->completedEvent);
			break;
		case WINHTTP_CALLBACK_STATUS_REQUEST_ERROR:
			operation->status = dwInternetStatus;
			operation->error = ((WINHTTP_ASYNC_RESULT*)lpvStatusInformation)->dwError;
			SetEvent(operation->completedEvent);
			break;
		case WINHTTP_CALLBACK_STATUS_HANDLE_CLOSING:
			SetEvent(operation->closedEvent);
			break;
		case WINHTTP_CALLBACK_STATUS_CONNECTING_TO_SERVER:
			operation->connecting = true;
			SetEvent(operation->progressEvent);
			break;
		default:
			// everything else says that the request is moving on
			SetEvent(operation->progressEvent);
			break;
		}
	}

	// waits for the WinHttp call that is in progress, the last error is set if it does not complete as expected
	inline bool _wait(_Operation* operation, HANDLE cancelEvent, DWORD timeout, DWORD expectedStatus)
	{
		HANDLE handles[3] = {operation->completedEvent, cancelEvent, operation->progressEvent};
		while (true)
		{
			DWORD result = WaitForMultipleObjects(3, handles, FALSE, timeout);
			if (result == WAIT_OBJECT_0)
			{
				if (operation->status == expectedStatus)
				{
					return true;
				}
				SetLastError(operation->status == WINHTTP_CALLBACK_STATUS_REQUEST_ERROR ? operation->error : ERROR_WINHTTP_INTERNAL_ERROR);
				return false;
			}
			if (result == WAIT_OBJECT_0 + 1)
			{
				SetLastError(ERROR_WINHTTP_OPERATION_CANCELLED);
				return false;
			}
			if (result != WAIT_OBJECT_0 + 2)
			{
				// nothing has happened for the time the request allows
				SetLastError(ERROR_WINHTTP_TIMEOUT);
				return false;
			}
			// the request has moved on, the time starts again
		}
	}

	// opens a request handle on the connection, sends the request and waits for the response, the last error is set if that fails
	inline bool _sendRequest(PlatformHttp::Request* request, HINTERNET hConnect, _Operation* operation, HANDLE cancelEvent, DWORD timeout,
		HINTERNET& hRequest, bool& callbackSet)
	{
		DWORD flags = WINHTTP_FLAG_ESCAPE_DISABLE | WINHTTP_FLAG_ESCAPE_DISABLE_QUERY | WINHTTP_FLAG_ESCAPE_PERCENT;
		if (request->url.getScheme() == HLTYPES_HTTPS_SCHEME)
		{
			flags |= WINHTTP_FLAG_SECURE;
		}
		hRequest = WinHttpOpenRequest(hConnect, request->methodName.wStr().c_str(), request->target.wStr().c_str(),
			nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
		if (hRequest == nullptr)
		{
			return false;
		}
		// only the request handle reports to the callback
		DWORD_PTR context = (DWORD_PTR)operation;
		if (!WinHttpSetOption(hRequest, WINHTTP_OPTION_CONTEXT_VALUE, &context, sizeof(context)) ||
			WinHttpSetStatusCallback(hRequest, &_statusCallback, WINHTTP_CALLBACK_FLAG_ALL_NOTIFICATIONS, 0) == WINHTTP_INVALID_STATUS_CALLBACK)
		{
			return false;
		}
		callbackSet = true;
		// the session belongs to all requests, a cookie that one server sets must not go along with the next request
		DWORD features = WINHTTP_DISABLE_COOKIES;
		WinHttpSetOption(hRequest, WINHTTP_OPTION_DISABLE_FEATURE, &features, sizeof(features));
		harray<hstr> headerLines = request->headers.keyValuePairs().mapped<hstr>(
			[](std::pair<hstr, hstr> pair) { return hsprintf("%s: %s", pair.first.cStr(), pair.second.cStr()); });
		if (headerLines.size() > 0)
		{
			hstr customHeaders = headerLines.joined(SAKIT_HTTP_DELIMITER) + SAKIT_HTTP_DELIMITER;
			WinHttpAddRequestHeaders(hRequest, customHeaders.wStr().c_str(), (ULONG)-1L, WINHTTP_ADDREQ_FLAG_ADD);
		}
		// WinHttp uses the body until the request handle is closed
		const char* data = (request->body.size() > 0 ? request->body.cStr() : nullptr);
		DWORD length = (DWORD)request->body.size();
		if (request->timeout > 0.0f)
		{
			int timeouts = (int)(request->timeout * 1000);
			WinHttpSetTimeouts(hRequest, timeouts, timeouts, timeouts, timeouts);
		}
		// WinHttp decompresses a response that the server has compressed with gzip, and removes Content-Encoding and Content-Length
		if (request->gzip)
		{
			DWORD decompression = WINHTTP_DECOMPRESSION_FLAG_GZIP;
			WinHttpSetOption(hRequest, WINHTTP_OPTION_DECOMPRESSION, &decompression, sizeof(decompression));
		}
		// send the request and wait for the response
		if (!request->reportUploadProgress)
		{
			return (WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, (LPVOID)data, length, length, (DWORD_PTR)operation) &&
				_wait(operation, cancelEvent, timeout, WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE) &&
				WinHttpReceiveResponse(hRequest, nullptr) && _wait(operation, cancelEvent, timeout, WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE));
		}
		// WinHttp reports nothing while it sends a body that it was given in one piece
		if (!WinHttpSendRequest(hRequest, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, length, (DWORD_PTR)operation) ||
			!_wait(operation, cancelEvent, timeout, WINHTTP_CALLBACK_STATUS_SENDREQUEST_COMPLETE))
		{
			return false;
		}
		DWORD sentLength = 0;
		while (sentLength < length)
		{
			if (!WinHttpWriteData(hRequest, (LPCVOID)&data[sentLength], std::min((DWORD)WRITE_CHUNK, length - sentLength), nullptr) ||
				!_wait(operation, cancelEvent, timeout, WINHTTP_CALLBACK_STATUS_WRITE_COMPLETE))
			{
				return false;
			}
			sentLength += operation->size;
			request->reportUpload((int64_t)sentLength, (int64_t)length);
		}
		return (WinHttpReceiveResponse(hRequest, nullptr) && _wait(operation, cancelEvent, timeout, WINHTTP_CALLBACK_STATUS_HEADERS_AVAILABLE));
	}

	// WinHttp can call the callback until it has reported that the handle is gone, what the callback uses has to stay until then:
	// false if that report does not come
	inline bool _closeRequest(HINTERNET hRequest, _Operation* operation, bool callbackSet)
	{
		WinHttpCloseHandle(hRequest);
		if (callbackSet && WaitForSingleObject(operation->closedEvent, CLOSE_TIMEOUT) != WAIT_OBJECT_0)
		{
			hlog::warn(logTag, "WinHttp did not report the end of a request handle!");
			return false;
		}
		return true;
	}

	inline bool _platformExecute(PlatformHttp::Request* request, hstr& error)
	{
		// WinHttp is used in asynchronous mode and this thread waits for each step: the wait can end exactly when the timeout
		// of the request has passed and when the request is canceled, a call that only returns when WinHttp is done cannot
		_Operation* operation = new _Operation();
		operation->completedEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
		operation->progressEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
		operation->closedEvent = CreateEvent(nullptr, TRUE, FALSE, nullptr);
		HANDLE cancelEvent = CreateEvent(nullptr, TRUE, FALSE, nullptr);
		DWORD timeout = (request->timeout > 0.0f ? (DWORD)(request->timeout * 1000.0f) : INFINITE);
		bool success = true;
		bool callbackSet = false;
		HINTERNET hSession = nullptr;
		HINTERNET hConnect = nullptr;
		HINTERNET hRequest = nullptr;
		if (!request->setCancelFunction([cancelEvent]() { SetEvent(cancelEvent); }))
		{
			success = false;
			SetLastError(ERROR_WINHTTP_OPERATION_CANCELLED);
			error = _getLastErrorMessage();
		}
		// initialize WinHttp session
		if (success)
		{
			hSession = _openSession();
			if (hSession == nullptr)
			{
				success = false;
				error = _getLastErrorMessage();
			}
		}
		// open connection
		if (success)
		{
			hConnect = WinHttpConnect(hSession, request->url.getHost().wStr().c_str(), request->url.getPort(), 0);
			if (hConnect == nullptr)
			{
				success = false;
				error = _getLastErrorMessage();
			}
		}
		// send the request
		if (success)
		{
			success = _sendRequest(request, hConnect, operation, cancelEvent, timeout, hRequest, callbackSet);
			DWORD lastError = GetLastError();
			// the server can close a connection that was kept open just as the request goes out on it, and WinHttp does not send the
			// request again by itself: a request that failed on a kept connection before the headers of the response had arrived goes
			// out once more, on a new connection
			if (!success && !operation->connecting && WaitForSingleObject(cancelEvent, 0) == WAIT_TIMEOUT &&
				(lastError == ERROR_WINHTTP_INVALID_SERVER_RESPONSE || lastError == ERROR_WINHTTP_CONNECTION_ERROR))
			{
				bool closed = _closeRequest(hRequest, operation, callbackSet);
				hRequest = nullptr;
				callbackSet = false;
				if (closed)
				{
					ResetEvent(operation->completedEvent);
					ResetEvent(operation->progressEvent);
					ResetEvent(operation->closedEvent);
					operation->status = 0;
					operation->error = 0;
					operation->size = 0;
					success = _sendRequest(request, hConnect, operation, cancelEvent, timeout, hRequest, callbackSet);
					lastError = GetLastError();
				}
				else
				{
					operation = nullptr; // not freed, the callback could still come
				}
			}
			if (!success)
			{
				SetLastError(lastError);
				error = _getLastErrorMessage();
			}
		}
		if (success)
		{
			HttpResponse& response = request->response;
			// status code
			DWORD dwStatusCode = 0;
			DWORD dwSize = sizeof(dwStatusCode);
			WinHttpQueryHeaders(hRequest, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX,
				&dwStatusCode, &dwSize, WINHTTP_NO_HEADER_INDEX);
			response.statusCode = (int)dwStatusCode;
			response.statusMessage = _queryHeader(hRequest, WINHTTP_QUERY_STATUS_TEXT);
			// headers, the first line is the status line
			harray<hstr> headerLines = _queryHeader(hRequest, WINHTTP_QUERY_RAW_HEADERS_CRLF).split(SAKIT_HTTP_DELIMITER, -1, true);
			if (headerLines.size() > 0)
			{
				headerLines.removeAt(0);
			}
			for (const hstr& headerLine : headerLines)
			{
				harray<hstr> pair = headerLine.split(":", 1); // only the first one is the delimiter, the value can contain more of them
				if (pair.size() == 2)
				{
					hstr value = (pair[1].startsWith(" ") ? pair[1](1, pair[1].size() - 1) : pair[1]);
					if (response.headers.hasKey(pair[0]))
					{
						response.headers[pair[0]] += ", " + value;
					}
					else
					{
						response.headers[pair[0]] = value;
					}
				}
			}
			int64_t expectedSize = -1LL;
			if (response.headers.hasKey(SAKIT_HTTP_RESPONSE_HEADER_CONTENT_LENGTH) && !response.headers.hasKey(SAKIT_HTTP_RESPONSE_HEADER_TRANSFER_ENCODING))
			{
				expectedSize = (int64_t)response.headers[SAKIT_HTTP_RESPONSE_HEADER_CONTENT_LENGTH];
			}
			request->reportHeaders(expectedSize);
			// body
			DWORD dwDownloaded = 0;
			do
			{
				if (!WinHttpQueryDataAvailable(hRequest, nullptr) ||
					!_wait(operation, cancelEvent, timeout, WINHTTP_CALLBACK_STATUS_DATA_AVAILABLE))
				{
					success = false;
					error = _getLastErrorMessage();
					break;
				}
				DWORD dwAvailable = operation->size;
				if (dwAvailable == 0)
				{
					break;
				}
				response.body.prepareManualWriteRaw((int)dwAvailable);
				do
				{
					DWORD dwRead = std::min((DWORD)READ_CHUNK, dwAvailable);
					dwAvailable -= dwRead;
					unsigned char* data = (unsigned char*)&response.body[response.body.position()];
					if (WinHttpReadData(hRequest, (LPVOID)data, dwRead, nullptr) &&
						_wait(operation, cancelEvent, timeout, WINHTTP_CALLBACK_STATUS_READ_COMPLETE))
					{
						dwDownloaded = operation->size;
						response.body.seek((int64_t)dwDownloaded);
						request->reportDownload(response.body.position());
					}
					else
					{
						success = false;
						error = _getLastErrorMessage();
						dwDownloaded = 0; // nothing more can be read
					}
				} while (dwDownloaded > 0 && dwAvailable > 0);
			} while (dwDownloaded > 0);
			// the body was prepared for all announced data, only the data that was actually read is kept
			response.body.truncateAtPosition();
			// WinHttp reports the end of data without an error when the server closes the connection before it has sent everything it announced
			if (success && request->method != HttpRequest::Method::Head && dwStatusCode != HTTP_STATUS_NO_CONTENT && dwStatusCode != HTTP_STATUS_NOT_MODIFIED &&
				expectedSize >= 0LL && response.body.size() < expectedSize)
			{
				success = false;
				SetLastError(ERROR_WINHTTP_CONNECTION_ERROR);
				error = _getLastErrorMessage();
			}
		}
		// clean up
		request->setCancelFunction(nullptr);
		if (hRequest != nullptr && !_closeRequest(hRequest, operation, callbackSet))
		{
			operation = nullptr; // not freed, the callback could still come
		}
		if (hConnect != nullptr)
		{
			WinHttpCloseHandle(hConnect);
		}
		CloseHandle(cancelEvent);
		if (operation != nullptr)
		{
			CloseHandle(operation->completedEvent);
			CloseHandle(operation->progressEvent);
			CloseHandle(operation->closedEvent);
			delete operation;
		}
		return success;
	}

	void PlatformHttp::_start(Request* request)
	{
		{
			std::scoped_lock lock(threadsMutex);
			threadCount++;
		}
		htask::runAsync([request]()
		{
			hstr error;
			// an empty error would be taken for a complete response
			if (!_platformExecute(request, error) && error == "")
			{
				error = "Request failed!";
			}
			// the request can be gone when this returns
			request->finish(error);
			std::scoped_lock lock(threadsMutex);
			threadCount--;
			threadsVariable.notify_all();
		});
	}

}
#endif
