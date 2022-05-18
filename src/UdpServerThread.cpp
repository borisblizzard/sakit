/// @file
/// @version 1.3
/// 
/// @section LICENSE
/// 
/// This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hstream.h>
#include <hltypes/hthread.h>

#include "PlatformSocket.h"
#include "sakit.h"
#include "Socket.h"
#include "SocketDelegate.h"
#include "UdpServerThread.h"
#include "UdpSocket.h"

namespace sakit
{
	UdpServerThread::UdpServerThread(PlatformSocket* socket, float* timeout, float* retryFrequency) :
		TimedThread(socket, timeout, retryFrequency)
	{
		this->name = "SAKit UDP server";
	}

	UdpServerThread::~UdpServerThread()
	{
		hmutex::ScopeLock lock(&this->streamsMutex);
		harray<hstream*> streams = this->streams;
		this->remoteHosts.clear();
		this->remotePorts.clear();
		this->streams.clear();
		lock.release();
		foreach (hstream*, it, streams)
		{
			delete (*it);
		}
	}

	void UdpServerThread::_updateProcess()
	{
		Host remoteHost;
		unsigned short remotePort = 0;
		hstream* stream = new hstream();
		hstr error;
		hmutex::ScopeLock lock;
		while (this->isRunning() && this->executing)
		{
			if (this->socket->receiveFrom(error, stream, remoteHost, remotePort) && stream->size() > 0)
			{
				stream->rewind();
				lock.acquire(&this->streamsMutex);
				this->remoteHosts += remoteHost;
				this->remotePorts += remotePort;
				this->streams += stream;
				lock.release();
				remoteHost = Host();
				remotePort = 0;
				stream = new hstream();
			}
			else
			{
				lock.acquire(&this->resultMutex);
				this->lastError = error;
				lock.release();
			}
			hthread::sleep(*this->retryFrequency * 1000.0f);
		}
		delete stream;
		lock.acquire(&this->resultMutex);
		this->result = State::Finished;
	}

}
