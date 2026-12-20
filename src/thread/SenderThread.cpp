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
#include "thread/SenderThread.h"

namespace sakit
{
	SenderThread::SenderThread(PlatformSocket* socket, float* timeout, float* retryFrequency) :
		TimedThread(socket, timeout, retryFrequency),
		stream(new hstream())
	{
		this->name = "SAKit sender";
	}

	SenderThread::~SenderThread()
	{
		delete this->stream;
	}

	void SenderThread::_updateProcess()
	{
		int count = (int)this->stream->size();
		while (this->isRunning() && this->executing)
		{
			hstr error;
			int sent = 0;
			if (!this->socket->send(error, this->stream, count, sent))
			{
				{
					std::scoped_lock innerLock(this->resultMutex);
					this->result = State::Failed;
					this->lastError = error;
				}
				this->stream->clear();
				return;
			}
			{
				std::scoped_lock sentCountLock(this->sentCountMutex);
				this->sentCount += sent;
			}
			if (this->stream->eof())
			{
				break;
			}
			hthread::sleep(*this->retryFrequency * 1000.0f);
		}
		{
			std::scoped_lock resultLock(this->resultMutex);
			this->result = State::Finished;
		}
		this->stream->clear();
	}

}
