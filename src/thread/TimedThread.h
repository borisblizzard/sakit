/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_TIMED_THREAD_H
#define SAKIT_TIMED_THREAD_H

#include <hltypes/harray.h>
#include <hltypes/hltypesUtil.h>

#include "sakit/Server.h"

#include "thread/WorkerThread.h"

namespace sakit
{
	class PlatformSocket;

	class TimedThread : public WorkerThread
	{
	public:
		TimedThread(PlatformSocket* socket, float* timeout, float* retryFrequency);

	protected:
		float* timeout = nullptr;
		float* retryFrequency = nullptr;

	};

}
#endif
