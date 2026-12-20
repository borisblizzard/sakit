/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hlog.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/Connector.h"
#include "sakit/ConnectorDelegate.h"
#include "sakit/sakit.h"

#include "platform/PlatformSocket.h"
#include "sakitUtil.h"
#include "thread/ConnectorThread.h"

namespace sakit
{
	Connector::Connector(PlatformSocket* socket, ConnectorDelegate* connectorDelegate) :
		_socket(socket),
		_connectorDelegate(connectorDelegate)
	{
	}

	Connector::~Connector()
	{
		if (this->_thread != nullptr)
		{
			this->_thread->join();
			delete this->_thread;
		}
	}

	void Connector::_integrate(State* stateValue, std::mutex* mutexStateValue, Host* remoteHost, unsigned short* remotePort, Host* localHost, unsigned short* localPort, float* timeout, float* retryFrequency)
	{
		this->_state = stateValue;
		this->_mutexState = mutexStateValue;
		this->_remoteHost = remoteHost;
		this->_remotePort = remotePort;
		this->_localHost = localHost;
		this->_localPort = localPort;
		this->_timeout = timeout;
		this->_retryFrequency = retryFrequency;
		this->_thread = new ConnectorThread(this->_socket, this->_timeout, this->_retryFrequency);
	}

	bool Connector::isConnecting()
	{
		std::scoped_lock lock(*this->_mutexState);
		return (*this->_state == State::Connecting);
	}

	bool Connector::isConnected()
	{
		std::scoped_lock lock(*this->_mutexState);
		return (*this->_state != State::Idle && *this->_state != State::Connecting);
	}

	bool Connector::isDisconnecting()
	{
		std::scoped_lock lock(*this->_mutexState);
		return (*this->_state == State::Disconnecting);
	}

	void Connector::_update(float timeDelta)
	{
		State state = State::Running;
		State result = State::Running;
		Host remoteHost;
		unsigned short remotePort = 0;
		{
			std::scoped_lock lock(*this->_mutexState, this->_thread->resultMutex);
			state = *this->_state;
			result = this->_thread->result;
			remoteHost = this->_thread->host;
			remotePort = this->_thread->port;
			Host localHost = this->_thread->localHost;
			unsigned short localPort = this->_thread->localPort;
			if (result == State::Running || result == State::Idle)
			{
				return;
			}
			this->_thread->state = State::Idle;
			this->_thread->result = State::Idle;
			if (result == State::Finished)
			{
				if (state == State::Connecting)
				{
					*this->_state = State::Connected;
					*this->_remoteHost = remoteHost;
					*this->_remotePort = remotePort;
					*this->_localHost = localHost;
					*this->_localPort = localPort;
				}
				else if (state == State::Disconnecting)
				{
					*this->_state = State::Idle;
					remoteHost = *this->_remoteHost;
					remotePort = *this->_remotePort;
					*this->_remoteHost = Host();
					*this->_remotePort = 0;
					*this->_localHost = Host();
					*this->_localPort = 0;
				}
			}
			else if (result == State::Failed)
			{
				if (state == State::Connecting)
				{
					*this->_state = State::Idle;
				}
				else if (state == State::Disconnecting)
				{
					*this->_state = State::Connected;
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
			if (state == State::Connecting)
			{
				this->_connectorDelegate->onConnected(this, remoteHost, remotePort);
			}
			else if (state == State::Disconnecting)
			{
				this->_connectorDelegate->onDisconnected(this, remoteHost, remotePort);
			}
		}
		else if (result == State::Failed)
		{
			if (state == State::Connecting)
			{
				this->_connectorDelegate->onConnectFailed(this, remoteHost, remotePort);
			}
			else if (state == State::Disconnecting)
			{
				this->_connectorDelegate->onDisconnectFailed(this, remoteHost, remotePort);
			}
		}
	}

	bool Connector::connect(Host remoteHost, unsigned short remotePort)
	{
		std::unique_lock lock(*this->_mutexState);
		State state = *this->_state;
		if (!this->_canConnect(state))
		{
			return false;
		}
		*this->_state = State::Connecting;
		lock.unlock();
		Host localHost;
		unsigned short localPort = 0;
		bool result = this->_socket->connect(this->_getLastError(), remoteHost, remotePort, localHost, localPort, *this->_timeout, *this->_retryFrequency);
		lock.lock();
		if (result)
		{
			*this->_remoteHost = remoteHost;
			*this->_remotePort = remotePort;
			*this->_localHost = localHost;
			*this->_localPort = localPort;
			*this->_state = State::Connected;
		}
		else
		{
			*this->_state = state;
		}
		return result;
	}
	
	bool Connector::disconnect()
	{
		std::unique_lock lock(*this->_mutexState);
		State state = *this->_state;
		if (!this->_canDisconnect(state))
		{
			return false;
		}
		*this->_state = State::Disconnecting;
		lock.unlock();
		bool result = this->_socket->disconnect();
		lock.lock();
		if (result)
		{
			*this->_remoteHost = Host();
			*this->_remotePort = 0;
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

	bool Connector::connectAsync(Host remoteHost, unsigned short remotePort)
	{
		std::scoped_lock lock(*this->_mutexState);
		if (!this->_canConnect(*this->_state))
		{
			return false;
		}
		*this->_state = State::Connecting;
		this->_thread->state = State::Connecting;
		this->_thread->result = State::Running;
		this->_thread->host = remoteHost;
		this->_thread->port = remotePort;
		this->_thread->start();
		return true;
	}
	
	bool Connector::disconnectAsync()
	{
		std::scoped_lock lock(*this->_mutexState);
		if (!this->_canDisconnect(*this->_state))
		{
			return false;
		}
		*this->_state = State::Disconnecting;
		this->_thread->state = State::Disconnecting;
		this->_thread->result = State::Running;
		this->_thread->start();
		return true;
	}

	bool Connector::_canConnect(State state) const
	{
		return _checkState(state, State::allowedConnectStates, "connect");
	}

	bool Connector::_canDisconnect(State state) const
	{
		return _checkState(state, State::allowedDisconnectStates, "disconnect");
	}

}
