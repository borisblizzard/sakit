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
#include "thread/BinderThread.h"

namespace sakit
{
	BinderThread::BinderThread(PlatformSocket* socket) :
		WorkerThread(socket)
	{
	}

	void BinderThread::_updateBinding()
	{
		hstr error;
		bool result = this->socket->bind(error, this->host, this->port);
		std::scoped_lock lock(this->resultMutex);
		this->result = (result ? State::Finished : State::Failed);
		this->lastError = error;
	}

	void BinderThread::_updateUnbinding()
	{
		bool result = this->socket->disconnect();
		std::scoped_lock lock(this->resultMutex);
		this->result = (result ? State::Finished : State::Failed);
	}

	void BinderThread::_updateProcess()
	{
		if (this->state == State::Binding)
		{
			this->_updateBinding();
		}
		else if (this->state == State::Unbinding)
		{
			this->_updateUnbinding();
		}
	}

}
