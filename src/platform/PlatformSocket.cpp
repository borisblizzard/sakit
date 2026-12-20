/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#define __HL_INCLUDE_PLATFORM_HEADERS
#include <hltypes/hplatform.h>
#ifndef _WIN32
#include <errno.h>
#endif

#include <hltypes/hlog.h>
#include <hltypes/hstring.h>

#include "sakit/HttpResponse.h"
#include "sakit/sakit.h"

#include "platform/PlatformSocket.h"

namespace sakit
{
	// making this thread-safe, you never know
	static std::mutex mutexPrint;

	bool PlatformSocket::_printLastError(hstr& error, chstr basicMessage, int code)
	{
		bool print = true;
		hstr message;
		{
			std::scoped_lock lock(mutexPrint);
#ifdef _WIN32
			if (code == 0)
			{
				code = WSAGetLastError();
			}
			if (code != 0 && code != WSAEWOULDBLOCK)
			{
				LPWSTR buffer = nullptr; // FormatMessage() allocates the text and writes its address into this
				if (FormatMessage(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
					nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), (LPWSTR)&buffer, 0, nullptr) > 0 && buffer != nullptr)
				{
					message = hstr::fromUnicode(buffer).split('\n').first().trimmedRight('\r'); // the text ends with a \r\n we don't want
					LocalFree(buffer); // FormatMessage() allocates with LocalAlloc()
				}
			}
			else
			{
				print = false;
			}
#else
			if (code == 0)
			{
				code = errno;
			}
			print = (code != 0 && code != EINPROGRESS && code != EAGAIN && code != EWOULDBLOCK);
			message = strerror(code);
#endif
		}
		if (print)
		{
			hstr printMessage = basicMessage;
			if (printMessage != "")
			{
				printMessage += ": ";
			}
			if (message == "")
			{
				message = hstr(code);
			}
			error = printMessage + message;
			hlog::error(logTag, error);
		}
		return print;
	}
	
}

