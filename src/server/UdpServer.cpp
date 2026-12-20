/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hlog.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/sakit.h"
#include "sakit/State.h"
#include "sakit/UdpServer.h"
#include "sakit/UdpServerDelegate.h"
#include "sakit/UdpSocket.h"

#include "platform/PlatformSocket.h"
#include "thread/SenderThread.h"
#include "thread/UdpServerThread.h"

namespace sakit
{
	UdpServer::UdpServer(UdpServerDelegate* udpServerDelegate) :
		Server(dynamic_cast<ServerDelegate*>(udpServerDelegate)),
		udpServerDelegate(udpServerDelegate)
	{
		this->socket->setConnectionLess(true);
		this->serverThread = this->udpServerThread = new UdpServerThread(this->socket, &this->timeout, &this->retryFrequency);
		this->__register();
	}

	UdpServer::~UdpServer()
	{
		this->__unregister();
	}
	
	void UdpServer::update(float timeDelta)
	{
		harray<Host> hosts;
		harray<unsigned short> ports;
		harray<hstream*> streams;
		{
			std::scoped_lock stateLock(this->mutexState, this->udpServerThread->resultMutex, this->udpServerThread->streamsMutex);
			if (this->udpServerThread->streams.size() > 0)
			{
				hosts = this->udpServerThread->remoteHosts;
				ports = this->udpServerThread->remotePorts;
				streams = this->udpServerThread->streams;
				this->udpServerThread->remoteHosts.clear();
				this->udpServerThread->remotePorts.clear();
				this->udpServerThread->streams.clear();
			}
			if (this->udpServerThread->lastError != "")
			{
				this->lastError = this->udpServerThread->lastError;
				this->udpServerThread->lastError = "";
			}
		}
		for_iter (i, 0, streams.size())
		{
			this->udpServerDelegate->onReceived(this, hosts[i], ports[i], streams[i]);
			delete streams[i];
		}
		Server::update(timeDelta);
	}

	bool UdpServer::receive(hstream* stream, Host& host, unsigned short& port)
	{
		{
			std::scoped_lock lock(this->mutexState);
			if (!this->_canStart(this->state))
			{
				return false;
			}
			this->state = State::Running;
		}
		float time = 0.0f;
		bool result = false;
		while (true)
		{
			if (this->socket->receiveFrom(this->lastError, stream, host, port))
			{
				if (stream->size() > 0)
				{
					result = true;
				}
				break;
			}
			time += this->retryFrequency;
			if (time >= this->timeout)
			{
				break;
			}
			hthread::sleep(this->retryFrequency * 1000.0f);
		}
		std::scoped_lock lock(this->mutexState);
		this->state = State::Bound;
		return result;
	}

}
