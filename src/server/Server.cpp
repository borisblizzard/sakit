/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/harray.h>
#include <hltypes/hlog.h>
#include <hltypes/hstring.h>

#include "sakit/sakit.h"
#include "sakit/Server.h"
#include "sakit/ServerDelegate.h"
#include "sakit/Socket.h"
#include "sakit/TcpSocket.h"

#include "platform/PlatformSocket.h"
#include "sakitUtil.h"
#include "thread/WorkerThread.h"

namespace sakit
{
	Server::Server(ServerDelegate* serverDelegate) :
		Base(),
		Binder(this->socket, dynamic_cast<BinderDelegate*>(serverDelegate)),
		serverDelegate(serverDelegate)
	{
		Binder::_integrate(&this->state, &this->mutexState, &this->localHost, &this->localPort);
	}

	Server::~Server()
	{
		if (this->serverThread != nullptr)
		{
			this->serverThread->join();
			delete this->serverThread;
		}
	}

	hstr& Server::_getLastError()
	{
		return this->lastError;
	}

	bool Server::isRunning()
	{
		std::scoped_lock lock(this->mutexState);
		return (this->state == State::Running);
	}

	bool Server::startAsync()
	{
		std::scoped_lock lock(this->mutexState);
		if (!this->_canStart(this->state))
		{
			return false;
		}
		this->state = State::Running;
		this->serverThread->result = State::Running;
		this->serverThread->start();
		return true;
	}

	bool Server::stopAsync()
	{
		std::scoped_lock lock(this->mutexState);
		if (!this->_canStop(this->state))
		{
			return false;
		}
		this->serverThread->executing = false;
		return true;
	}

	void Server::update(float timeDelta)
	{
		Binder::_update(timeDelta);
		State result = State::Running;
		{
			std::scoped_lock stateLock(this->mutexState, this->serverThread->resultMutex);
			result = this->serverThread->result;
			if (result == State::Running || result == State::Idle)
			{
				return;
			}
			this->serverThread->result = State::Idle;
			this->state = State::Bound;
			if (this->serverThread->lastError != "")
			{
				this->lastError = this->serverThread->lastError;
				this->serverThread->lastError = "";
			}
		}
		// delegate calls
		if (result == State::Finished)
		{
			this->serverDelegate->onStopped(this);
		}
		else if (result == State::Failed)
		{
			this->serverDelegate->onStartFailed(this);
		}
	}

	bool Server::_canStart(State state) const
	{
		return _checkState(state, State::allowedServerStartStates, "start");
	}

	bool Server::_canStop(State state) const
	{
		return _checkState(state, State::allowedServerStopStates, "stop");
	}

}
