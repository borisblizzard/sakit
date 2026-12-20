/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_SENDER_THREAD_H
#define SAKIT_SENDER_THREAD_H

#include <hltypes/hltypesUtil.h>
#include <hltypes/hstream.h>

#include "sakit/Socket.h"

#include "thread/TimedThread.h"

namespace sakit
{
	class PlatformSocket;
	class Socket;

	class SenderThread : public TimedThread
	{
	public:
		friend class Socket;

		SenderThread(PlatformSocket* socket, float* timeout, float* retryFrequency);
		~SenderThread();

	protected:
		hstream* stream = nullptr;
		int sentCount = 0;
		std::mutex sentCountMutex;

		void _updateProcess() override;

	};

}
#endif
