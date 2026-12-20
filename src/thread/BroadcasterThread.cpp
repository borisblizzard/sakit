/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <stdlib.h>

#include <hltypes/hstream.h>
#include <hltypes/hthread.h>

#include "sakit/sakit.h"
#include "sakit/SocketDelegate.h"

#include "platform/PlatformSocket.h"
#include "thread/BroadcasterThread.h"

namespace sakit
{
	BroadcasterThread::BroadcasterThread(PlatformSocket* socket) :
		WorkerThread(socket),
		stream(new hstream())
	{
	}

	BroadcasterThread::~BroadcasterThread()
	{
		delete this->stream;
	}

	void BroadcasterThread::_updateProcess()
	{
		hstr error;
		bool result = this->socket->broadcast(error, this->adapters, this->remotePort, this->stream, (int)this->stream->size());
		std::scoped_lock lock(this->resultMutex);
		this->result = (result ? State::Finished : State::Failed);
		this->lastError = error;
		this->stream->clear();
	}

}
