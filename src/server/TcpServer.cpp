/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include "sakit/sakit.h"
#include "sakit/TcpServer.h"
#include "sakit/TcpServerDelegate.h"
#include "sakit/TcpSocket.h"

#include "platform/PlatformSocket.h"
#include "thread/TcpServerThread.h"

namespace sakit
{
	TcpServer::TcpServer(TcpServerDelegate* tcpServerDelegate, TcpSocketDelegate* acceptedDelegate) :
		Server(dynamic_cast<ServerDelegate*>(tcpServerDelegate)),
		tcpServerDelegate(tcpServerDelegate),
		acceptedDelegate(acceptedDelegate)
	{
		this->serverThread = this->tcpServerThread = new TcpServerThread(this->socket, this->acceptedDelegate, &this->timeout, &this->retryFrequency);
		this->socket->setConnectionLess(false);
		this->__register();
	}

	TcpServer::~TcpServer()
	{
		this->__unregister();
		this->sockets.deleteEach();
	}
	
	harray<TcpSocket*> TcpServer::deleteDisconnectedSockets()
	{
		this->_updateSockets();
		return this->sockets;
	}

	void TcpServer::update(float timeDelta)
	{
		for (TcpSocket* socket : this->sockets)
		{
			socket->update(timeDelta);
		}
		this->_updateSockets();
		harray<TcpSocket*> sockets;
		{
			std::scoped_lock lock(this->mutexState, this->tcpServerThread->resultMutex, this->tcpServerThread->socketsMutex);
			if (this->tcpServerThread->sockets.size() > 0)
			{
				sockets = this->tcpServerThread->sockets;
				this->tcpServerThread->sockets.clear();
				this->sockets += sockets;
			}
			if (this->tcpServerThread->lastError != "")
			{
				this->lastError = this->tcpServerThread->lastError;
				this->tcpServerThread->lastError = "";
			}
		}
		for (TcpSocket* socket : sockets)
		{
			this->tcpServerDelegate->onAccepted(this, socket);
		}
		Server::update(timeDelta);
	}

	TcpSocket* TcpServer::accept()
	{
		{
			std::scoped_lock stateLock(this->mutexState);
			if (!this->_canStart(this->state))
			{
				return nullptr;
			}
			this->state = State::Running;
		}
		TcpSocket* tcpSocket = new TcpSocket(this->acceptedDelegate, true);
		float time = 0.0f;
		while (true)
		{
			if (!this->socket->listen(this->lastError))
			{
				delete tcpSocket;
				tcpSocket = nullptr;
				break;
			}
			if (this->socket->accept(this->lastError, tcpSocket))
			{
				this->sockets += tcpSocket;
				break;
			}
			time += this->retryFrequency;
			if (time >= this->timeout)
			{
				delete tcpSocket;
				tcpSocket = nullptr;
				break;
			}
			hthread::sleep(this->retryFrequency * 1000.0f);
		}
		std::scoped_lock stateLock(this->mutexState);
		this->state = State::Bound;
		return tcpSocket;
	}

	void TcpServer::_updateSockets()
	{
		harray<TcpSocket*> sockets = this->sockets;
		this->sockets.clear();
		for (TcpSocket* socket : sockets)
		{
			if (socket->isConnected())
			{
				this->sockets += socket;
			}
			else
			{
				delete socket;
			}
		}
	}
	
}
