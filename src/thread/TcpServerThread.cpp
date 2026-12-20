/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hstream.h>
#include <hltypes/hthread.h>

#include "sakit/sakit.h"
#include "sakit/Socket.h"
#include "sakit/SocketDelegate.h"
#include "sakit/TcpSocket.h"

#include "platform/PlatformSocket.h"
#include "thread/TcpServerThread.h"

namespace sakit
{
	TcpServerThread::TcpServerThread(PlatformSocket* socket, TcpSocketDelegate* acceptedDelegate, float* timeout, float* retryFrequency) :
		TimedThread(socket, timeout, retryFrequency),
		acceptedDelegate(acceptedDelegate)
	{
		this->name = "SAKit TCP server";
	}

	TcpServerThread::~TcpServerThread()
	{
		std::scoped_lock lock(this->socketsMutex);
		this->sockets.deleteEach();
	}

	void TcpServerThread::_updateProcess()
	{
		TcpSocket* tcpSocket = new TcpSocket(this->acceptedDelegate, true);
		while (this->isRunning() && this->executing)
		{
			hstr error;
			if (!this->socket->listen(error))
			{
				delete tcpSocket;
				{
					std::scoped_lock resultLock(this->resultMutex);
					this->result = State::Failed;
					this->lastError = error;
				}
				return;
			}
			if (this->socket->accept(error, tcpSocket))
			{
				{
					std::scoped_lock socketLock(this->socketsMutex);
					this->sockets += tcpSocket;
				}
				tcpSocket = new TcpSocket(this->acceptedDelegate, true);
			}
			else
			{
				std::scoped_lock resultLock(this->resultMutex);
				this->lastError = error;
			}
			hthread::sleep(*this->retryFrequency * 1000.0f);
		}
		delete tcpSocket;
		std::scoped_lock resultLock(this->resultMutex);
		this->result = State::Finished;
	}

}
