/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hlog.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/Binder.h"
#include "sakit/BinderDelegate.h"

#include "platform/PlatformSocket.h"
#include "sakitUtil.h"
#include "thread/BinderThread.h"

namespace sakit
{
	Binder::Binder(PlatformSocket* socket, BinderDelegate* binderDelegate) :
		_socket(socket),
		_binderDelegate(binderDelegate)
	{
	}

	Binder::~Binder()
	{
		if (this->_thread != nullptr)
		{
			this->_thread->join();
			delete this->_thread;
		}
	}

	void Binder::_integrate(State* stateValue, std::mutex* mutexStateValue, Host* localHost, unsigned short* localPort)
	{
		this->_state = stateValue;
		this->_mutexState = mutexStateValue;
		this->_localHost = localHost;
		this->_localPort = localPort;
		this->_thread = new BinderThread(this->_socket);
	}

	bool Binder::isBinding()
	{
		std::scoped_lock lock(*this->_mutexState);
		return (*this->_state == State::Binding);
	}

	bool Binder::isBound()
	{
		std::scoped_lock lock(*this->_mutexState);
		return (*this->_state != State::Idle && *this->_state != State::Binding);
	}

	bool Binder::isUnbinding()
	{
		std::scoped_lock lock(*this->_mutexState);
		return (*this->_state == State::Unbinding);
	}

	void Binder::_update(float timeDelta)
	{
		State state = State::Running;
		State result = State::Running;
		Host localHost;
		unsigned short localPort = 0;
		{
			std::scoped_lock lock(*this->_mutexState, this->_thread->resultMutex);
			state = *this->_state;
			result = this->_thread->result;
			localHost = this->_thread->host;
			localPort = (unsigned short)(int)this->_thread->port;
			if (result == State::Running || result == State::Idle)
			{
				return;
			}
			this->_thread->state = State::Idle;
			this->_thread->result = State::Idle;
			if (result == State::Finished)
			{
				if (state == State::Binding)
				{
					*this->_state = State::Bound;
					*this->_localHost = localHost;
					*this->_localPort = localPort;
				}
				else if (state == State::Unbinding)
				{
					*this->_state = State::Idle;
					localHost = *this->_localHost;
					localPort = *this->_localPort;
					*this->_localHost = Host();
					*this->_localPort = 0;
				}
			}
			else if (result == State::Failed)
			{
				if (state == State::Binding)
				{
					*this->_state = State::Idle;
				}
				else if (state == State::Unbinding)
				{
					*this->_state = State::Bound;
				}
			}
			if (this->_thread->lastError != "")
			{
				this->_getLastError() = this->_thread->lastError;
				this->_thread->lastError = "";
			}
		}
		// delegate calls
		if (result == State::Finished)
		{
			if (state == State::Binding)
			{
				this->_binderDelegate->onBound(this, localHost, localPort);
			}
			else if (state == State::Unbinding)
			{
				this->_binderDelegate->onUnbound(this, localHost, localPort);
			}
		}
		else if (result == State::Failed)
		{
			if (state == State::Binding)
			{
				this->_binderDelegate->onBindFailed(this, localHost, localPort);
			}
			else if (state == State::Unbinding)
			{
				this->_binderDelegate->onUnbindFailed(this, localHost, localPort);
			}
		}
	}

	bool Binder::bind(Host localHost, unsigned short localPort)
	{
		std::unique_lock lock(*this->_mutexState);
		State state = *this->_state;
		if (!this->_canBind(state))
		{
			return false;
		}
		*this->_state = State::Binding;
		lock.unlock();
		bool result = this->_socket->bind(this->_getLastError(), localHost, localPort);
		lock.lock();
		if (result)
		{
			*this->_localHost = localHost;
			*this->_localPort = localPort;
			*this->_state = State::Bound;
		}
		else
		{
			*this->_state = state;
		}
		return result;
	}
	
	bool Binder::bind(unsigned short localPort)
	{
		return this->bind(Host::Any, localPort);
	}
	
	bool Binder::unbind()
	{
		std::unique_lock lock(*this->_mutexState);
		State state = *this->_state;
		if (!this->_canUnbind(state))
		{
			return false;
		}
		*this->_state = State::Unbinding;
		lock.unlock();
		bool result = this->_socket->disconnect();
		lock.lock();
		if (result)
		{
			*this->_localHost = Host();
			*this->_localPort = 0;
			*this->_state = State::Idle;
		}
		else
		{
			*this->_state = state;
		}
		return result;
	}

	bool Binder::bindAsync(Host localHost, unsigned short localPort)
	{
		std::scoped_lock lock(*this->_mutexState);
		if (!this->_canBind(*this->_state))
		{
			return false;
		}
		*this->_state = State::Binding;
		this->_thread->state = State::Binding;
		this->_thread->result = State::Running;
		this->_thread->host = localHost;
		this->_thread->port = localPort;
		this->_thread->start();
		return true;
	}
	
	bool Binder::bindAsync(unsigned short localPort)
	{
		return this->bindAsync(Host::Any, localPort);
	}
	
	bool Binder::unbindAsync()
	{
		std::scoped_lock lock(*this->_mutexState);
		if (!this->_canUnbind(*this->_state))
		{
			return false;
		}
		*this->_state = State::Unbinding;
		this->_thread->state = State::Unbinding;
		this->_thread->result = State::Running;
		this->_thread->start();
		return true;
	}

	bool Binder::_canBind(State state) const
	{
		return _checkState(state, State::allowedBindStates, "bind");
	}

	bool Binder::_canUnbind(State state) const
	{
		return _checkState(state, State::allowedUnbindStates, "unbind");
	}

}
