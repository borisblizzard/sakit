/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hstream.h>
#include <hltypes/hthread.h>

#include "sakit/sakit.h"
#include "sakit/SocketDelegate.h"

#include "platform/PlatformSocket.h"
#include "thread/UdpReceiverThread.h"

namespace sakit
{
	UdpReceiverThread::UdpReceiverThread(PlatformSocket* socket, float* timeout, float* retryFrequency) :
		ReceiverThread(socket, timeout, retryFrequency)
	{
		this->name = "SAKit UDP receiver";
	}

	UdpReceiverThread::~UdpReceiverThread()
	{
		harray<hstream*> currentStreams;
		{
			std::scoped_lock lock(this->streamsMutex);
			currentStreams = this->streams;
			this->streams.clear();
			this->remoteHosts.clear();
			this->remotePorts.clear();
		}
		currentStreams.deleteEach();
	}

	void UdpReceiverThread::_updateProcess()
	{
		int count = this->maxValue;
		while (this->isRunning() && this->executing)
		{
			hstr error;
			hstream* stream = new hstream();
			Host host;
			unsigned short port = 0;
			if (this->socket->receiveFrom(error, stream, host, port) && stream->size() > 0)
			{
				stream->rewind();
				std::scoped_lock streamsLock(this->streamsMutex);
				this->streams += stream;
				this->remoteHosts += host;
				this->remotePorts += port;
				stream = nullptr;
			}
			else
			{
				std::scoped_lock resultLock(this->resultMutex);
				this->lastError = error;
			}
			if (stream != nullptr)
			{
				delete stream;
			}
			count--;
			if (this->maxValue > 0 && count == 0)
			{
				break;
			}
			hthread::sleep(*this->retryFrequency * 1000.0f);
		}
		std::scoped_lock resultLock(this->resultMutex);
		this->result = State::Finished;
	}

}
