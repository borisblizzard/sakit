/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hstream.h>
#include <hltypes/hthread.h>

#include "sakit/sakit.h"
#include "sakit/SocketDelegate.h"

#include "platform/PlatformSocket.h"
#include "thread/TcpReceiverThread.h"

namespace sakit
{
	TcpReceiverThread::TcpReceiverThread(PlatformSocket* socket, float* timeout, float* retryFrequency) :
		ReceiverThread(socket, timeout, retryFrequency),
		stream(new hstream())
	{
		this->name = "SAKit TCP receiver";
	}

	TcpReceiverThread::~TcpReceiverThread()
	{
		delete this->stream;
	}

	void TcpReceiverThread::_updateProcess()
	{
		int remaining = this->maxValue;
		while (this->isRunning() && this->executing)
		{
			hstr error;
			if (!this->socket->receive(error, this->stream, remaining, &this->streamMutex))
			{
				std::scoped_lock lock(this->resultMutex);
				this->result = State::Failed;
				this->lastError = error;
				return;
			}
			if (this->maxValue > 0 && remaining == 0)
			{
				break;
			}
			hthread::sleep(*this->retryFrequency * 1000.0f);
		}
		std::scoped_lock lock(this->resultMutex);
		this->result = State::Finished;
	}

}
