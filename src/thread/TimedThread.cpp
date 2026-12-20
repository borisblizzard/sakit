/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include "platform/PlatformSocket.h"
#include "thread/TimedThread.h"

namespace sakit
{
	TimedThread::TimedThread(PlatformSocket* socket, float* timeout, float* retryFrequency) :
		WorkerThread(socket),
		timeout(timeout),
		retryFrequency(retryFrequency)
	{
		this->name = "SAKit timed worker";
	}

}
