/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_RECEIVER_THREAD_H
#define SAKIT_RECEIVER_THREAD_H

#include <mutex>

#include <hltypes/hltypesUtil.h>
#include <hltypes/hstream.h>

#include "sakit/Socket.h"

#include "thread/TimedThread.h"

namespace sakit
{
	class PlatformSocket;
	class Socket;

	class ReceiverThread : public TimedThread
	{
	public:
		friend class Socket;

		ReceiverThread(PlatformSocket* socket, float* timeout, float* retryFrequency);

	protected:
		int maxValue = 0;

	};

}
#endif
