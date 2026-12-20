/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_BASE_H
#define SAKIT_BASE_H

#include <mutex>

#include <hltypes/hltypesUtil.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/Host.h"
#include "sakit/sakitExport.h"
#include "sakit/State.h"

namespace sakit
{
	class PlatformSocket;

	class sakitExport Base
	{
	public:
		virtual ~Base();

		HL_DEFINE_GET(Host, localHost, LocalHost);
		HL_DEFINE_GET(unsigned short, localPort, LocalPort);
		HL_DEFINE_GET(float, timeout, Timeout);
		HL_DEFINE_GET(float, retryFrequency, RetryFrequency);
		HL_DEFINE_GET(hstr, lastError, LastError);

		void setTimeout(float timeout, float retryFrequency = 0.01f);

		virtual void update(float timeDelta = 0.0f) = 0;

	protected:
		PlatformSocket* socket = nullptr;
		State state = State::Idle;
		std::mutex mutexState;
		Host localHost;
		unsigned short localPort = 0;
		float timeout = 0.0f;
		float retryFrequency = 0.0f;
		hstr lastError;

		Base();

		int _sendDirect(hstream* stream, int count);
		int _receiveDirect(hstream* stream, int maxCount);
		int _receiveFromDirect(hstream* stream, Host& remoteHost, unsigned short& remotePort);

		void __register();
		void __unregister();

	private:
		Base(const Base& other) = delete;

	};

}
#endif
