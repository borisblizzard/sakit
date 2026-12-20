/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hstream.h>
#include <hltypes/hthread.h>

#include "sakit/sakit.h"
#include "sakit/Socket.h"
#include "sakit/SocketDelegate.h"
#include "sakit/State.h"

#include "platform/PlatformSocket.h"
#include "thread/ConnectorThread.h"

namespace sakit
{
	ConnectorThread::ConnectorThread(PlatformSocket* socket, float* timeout, float* retryFrequency) :
		TimedThread(socket, timeout, retryFrequency)
	{
		this->name = "SAKit connector";
	}

	void ConnectorThread::_updateConnecting()
	{
		Host localHost;
		unsigned short localPort = 0;
		hstr error;
		bool result = this->socket->connect(error, this->host, this->port, localHost, localPort, *this->timeout, *this->retryFrequency);
		std::scoped_lock lock(this->resultMutex);
		if (result)
		{
			this->result = State::Finished;
			this->localHost = localHost;
			this->localPort = localPort;
		}
		else
		{
			this->result = State::Failed;
			this->lastError = error;
		}
	}

	void ConnectorThread::_updateDisconnecting()
	{
		bool result = this->socket->disconnect();
		std::scoped_lock lock(this->resultMutex);
		this->result = (result ? State::Finished : State::Failed);
	}

	void ConnectorThread::_updateProcess()
	{
		if (this->state == State::Connecting)
		{
			this->_updateConnecting();
		}
		else if (this->state == State::Disconnecting)
		{
			this->_updateDisconnecting();
		}
	}

}
