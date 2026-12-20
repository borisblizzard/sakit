/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hstream.h>
#include <hltypes/hthread.h>

#include "sakit/sakit.h"
#include "sakit/SocketDelegate.h"

#include "platform/PlatformSocket.h"
#include "thread/ReceiverThread.h"

namespace sakit
{
	ReceiverThread::ReceiverThread(PlatformSocket* socket, float* timeout, float* retryFrequency) :
		TimedThread(socket, timeout, retryFrequency)
	{
		this->name = "SAKit receiver";
	}

}
