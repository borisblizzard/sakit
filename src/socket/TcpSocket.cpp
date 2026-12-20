/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hlog.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/sakit.h"
#include "sakit/TcpSocket.h"
#include "sakit/TcpSocketDelegate.h"

#include "platform/PlatformSocket.h"
#include "sakitUtil.h"
#include "thread/ConnectorThread.h"
#include "thread/SenderThread.h"
#include "thread/TcpReceiverThread.h"

namespace sakit
{
	TcpSocket::TcpSocket(TcpSocketDelegate* socketDelegate) :
		Socket(dynamic_cast<SocketDelegate*>(socketDelegate), State::Connected),
		Connector(this->socket, dynamic_cast<ConnectorDelegate*>(socketDelegate)),
		tcpSocketDelegate(socketDelegate)
	{
		this->socket->setConnectionLess(false);
		this->receiver = this->tcpReceiver = new TcpReceiverThread(this->socket, &this->timeout, &this->retryFrequency);
		Connector::_integrate(&this->state, &this->mutexState, &this->remoteHost, &this->remotePort, &this->localHost, &this->localPort, &this->timeout, &this->retryFrequency);
		this->__register();
	}

	TcpSocket::TcpSocket(TcpSocketDelegate* socketDelegate, bool internalSocket) :
		Socket(dynamic_cast<SocketDelegate*>(socketDelegate), State::Connected),
		Connector(this->socket, dynamic_cast<ConnectorDelegate*>(socketDelegate)),
		internalSocket(true)
	{
		this->tcpSocketDelegate = socketDelegate;
		this->socket->setConnectionLess(false);
		this->receiver = this->tcpReceiver = new TcpReceiverThread(this->socket, &this->timeout, &this->retryFrequency);
		Connector::_integrate(&this->state, &this->mutexState, &this->remoteHost, &this->remotePort, &this->localHost, &this->localPort, &this->timeout, &this->retryFrequency);
	}

	TcpSocket::~TcpSocket()
	{
		if (!this->internalSocket)
		{
			this->__unregister();
		}
	}

	hstr& TcpSocket::_getLastError()
	{
		return this->lastError;
	}

	bool TcpSocket::setNagleAlgorithmActive(bool value)
	{
		return this->socket->setNagleAlgorithmActive(this->lastError, value);
	}

	void TcpSocket::update(float timeDelta)
	{
		Socket::update(timeDelta);
		Connector::_update(timeDelta);
	}

	void TcpSocket::_updateReceiving()
	{
		hstream* stream = nullptr;
		State result = State::Running;
		{
			std::unique_lock stateLock(this->mutexState);
			std::unique_lock threadResultLock(this->receiver->resultMutex);
			{
				std::scoped_lock threadStreamLock(this->tcpReceiver->streamMutex);
				if (this->tcpReceiver->stream->size() > 0)
				{
					stream = this->tcpReceiver->stream;
					this->tcpReceiver->stream = new hstream();
				}
			}
			result = this->receiver->result;
			if (result == State::Running || result == State::Idle)
			{
				threadResultLock.unlock();
				stateLock.unlock();
				if (stream != nullptr)
				{
					stream->rewind();
					this->tcpSocketDelegate->onReceived(this, stream);
					delete stream;
				}
				return;
			}
			this->receiver->result = State::Idle;
			this->state = (this->state == State::SendingReceiving ? State::Sending : this->idleState);
			if (this->receiver->lastError != "")
			{
				this->lastError = this->receiver->lastError;
				this->receiver->lastError = "";
			}
		}
		if (stream != nullptr)
		{
			stream->rewind();
			this->tcpSocketDelegate->onReceived(this, stream);
			delete stream;
		}
		// delegate calls
		if (result == State::Finished)
		{
			this->socketDelegate->onReceiveFinished(this);
		}
		else if (result == State::Failed)
		{
			this->tcpSocketDelegate->onReceiveFailed(this);
		}
	}

	int TcpSocket::receive(hstream* stream, int maxCount)
	{
		if (!this->_prepareReceive(stream))
		{
			return 0;
		}
		return this->_finishReceive(this->_receiveDirect(stream, maxCount));
	}
	
	hstr TcpSocket::receive(int maxCount)
	{
		hstream stream;
		int size = this->receive(&stream, maxCount);
		unsigned char terminator = 0;
		stream.writeRaw(&terminator, 1); // Terminator 2 was better though
		return hstr((char*)stream, size);
	}

	bool TcpSocket::startReceiveAsync(int maxCount)
	{
		return this->_startReceiveAsync(maxCount);
	}

	void TcpSocket::_activateConnection(Host remoteHost, unsigned short remotePort, Host localHost, unsigned short localPort)
	{
		SocketBase::_activateConnection(remoteHost, remotePort, localHost, localPort);
		std::scoped_lock lock(this->mutexState);
		this->state = State::Connected;
	}

}
