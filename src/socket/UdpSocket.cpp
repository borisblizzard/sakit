/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hlog.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/sakit.h"
#include "sakit/State.h"
#include "sakit/UdpSocket.h"
#include "sakit/UdpSocketDelegate.h"

#include "platform/PlatformSocket.h"
#include "sakitUtil.h"
#include "thread/BroadcasterThread.h"
#include "thread/SenderThread.h"
#include "thread/UdpReceiverThread.h"

namespace sakit
{
	UdpSocket::UdpSocket(UdpSocketDelegate* socketDelegate) :
		Socket(dynamic_cast<SocketDelegate*>(socketDelegate), State::Bound),
		Binder(this->socket, dynamic_cast<BinderDelegate*>(socketDelegate)),
		udpSocketDelegate(socketDelegate)
	{
		this->socket->setConnectionLess(true);
		this->receiver = this->udpReceiver = new UdpReceiverThread(this->socket, &this->timeout, &this->retryFrequency);
		this->broadcaster = new BroadcasterThread(this->socket);
		Binder::_integrate(&this->state, &this->mutexState, &this->localHost, &this->localPort);
		this->__register();
	}

	UdpSocket::~UdpSocket()
	{
		this->__unregister();
		this->broadcaster->join();
		delete this->broadcaster;
	}

	hstr& UdpSocket::_getLastError()
	{
		return this->lastError;
	}

	bool UdpSocket::hasDestination() const
	{
		return this->socket->isConnected();
	}

	void UdpSocket::_clear()
	{
		this->remoteHost = Host();
		this->remotePort = 0;
		this->localHost = Host();
		this->localPort = 0;
		this->multicastHosts.clear();
		this->socket->disconnect();
	}

	bool UdpSocket::setDestination(Host remoteHost, unsigned short remotePort)
	{
		std::unique_lock lock(this->mutexState);
		if (!this->_canSetDestination(this->state))
		{
			return false;
		}
		this->state = State::Connecting; // just a precaution
		lock.unlock();
		// this is not a real connect on UDP, it just does its job of setting a proper remote host
		bool result = this->socket->connect(this->lastError, remoteHost, remotePort, this->localHost, this->localPort, this->timeout, this->retryFrequency);
		lock.lock();
		if (result)
		{
			this->remoteHost = remoteHost;
			this->remotePort = remotePort;
		}
		else
		{
			this->remoteHost = Host();
			this->remotePort = 0;
		}
		this->state = State::Bound;
		return result;
	}

	bool UdpSocket::joinMulticastGroup(Host interfaceHost, Host groupAddress)
	{
		{
			std::scoped_lock lock(this->mutexState);
			if (!this->_canJoinMulticastGroup(this->state))
			{
				return false;
			}
		}
		bool result = this->socket->joinMulticastGroup(this->lastError, interfaceHost, groupAddress);
		if (result)
		{
			this->multicastHosts += std::pair<Host, Host>(interfaceHost, groupAddress);
		}
		return result;
	}

	bool UdpSocket::leaveMulticastGroup(Host interfaceHost, Host groupAddress)
	{
		std::pair<Host, Host> pair(interfaceHost, groupAddress);
		if (!this->multicastHosts.has(pair))
		{
			hlog::warnf(logTag, "Cannot leave multicast group, interface %s is not assigned to group %s!", interfaceHost.toString().cStr(), groupAddress.toString().cStr());
			return false;
		}
		{
			std::scoped_lock lock(this->mutexState);
			if (!this->_canLeaveMulticastGroup(this->state))
			{
				return false;
			}
		}
		bool result = this->socket->leaveMulticastGroup(this->lastError, interfaceHost, groupAddress);
		if (result)
		{
			this->multicastHosts -= pair;
		}
		return result;
	}

	bool UdpSocket::setMulticastInterface(Host interfaceHost)
	{
		return this->socket->setMulticastInterface(this->lastError, interfaceHost);
	}

	bool UdpSocket::setMulticastTtl(int value)
	{
		return this->socket->setMulticastTtl(this->lastError, value);
	}

	bool UdpSocket::setMulticastLoopback(bool value)
	{
		return this->socket->setMulticastLoopback(this->lastError, value);
	}

	void UdpSocket::update(float timeDelta)
	{
		Binder::_update(timeDelta);
		Socket::update(timeDelta);
		State result = State::Running;
		{
			std::scoped_lock lock(this->mutexState, this->broadcaster->resultMutex);
			result = this->broadcaster->result;
			if (result == State::Running || result == State::Idle)
			{
				return;
			}
			this->broadcaster->result = State::Idle;
			this->state = (this->state == State::SendingReceiving ? State::Receiving : this->idleState);
			if (this->broadcaster->lastError != "")
			{
				this->lastError = this->broadcaster->lastError;
				this->broadcaster->lastError = "";
			}
		}
		// delegate calls
		if (result == State::Finished)
		{
			this->udpSocketDelegate->onBroadcastFinished(this);
		}
		else if (result == State::Failed)
		{
			this->udpSocketDelegate->onBroadcastFailed(this);
		}
	}

	void UdpSocket::_updateReceiving()
	{
		harray<Host> remoteHosts;
		harray<unsigned short> remotePorts;
		State result = State::Running;
		harray<hstream*> streams;
		{
			std::unique_lock stateLock(this->mutexState);
			std::unique_lock threadResultLock(this->receiver->resultMutex);
			{
				std::scoped_lock threadStreamsLock(this->udpReceiver->streamsMutex);
				if (this->udpReceiver->streams.size() > 0)
				{
					remoteHosts = this->udpReceiver->remoteHosts;
					remotePorts = this->udpReceiver->remotePorts;
					streams = this->udpReceiver->streams;
					this->udpReceiver->remoteHosts.clear();
					this->udpReceiver->remotePorts.clear();
					this->udpReceiver->streams.clear();
				}
			}
			result = this->receiver->result;
			if (result == State::Running || result == State::Idle)
			{
				threadResultLock.unlock();
				stateLock.unlock();
				for_iter (i, 0, streams.size())
				{
					this->udpSocketDelegate->onReceived(this, remoteHosts[i], remotePorts[i], streams[i]);
					delete streams[i];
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
		for_iter (i, 0, streams.size())
		{
			this->udpSocketDelegate->onReceived(this, remoteHosts[i], remotePorts[i], streams[i]);
			delete streams[i];
		}
		// delegate calls
		if (result == State::Finished)
		{
			this->socketDelegate->onReceiveFinished(this);
		}
	}

	int UdpSocket::receive(hstream* stream, Host& remoteHost, unsigned short& remotePort)
	{
		if (!this->_prepareReceive(stream))
		{
			return 0;
		}
		return this->_finishReceive(this->_receiveFromDirect(stream, remoteHost, remotePort));
	}
	
	hstr UdpSocket::receive(Host& remoteHost, unsigned short& remotePort)
	{
		hstream stream;
		int size = this->receive(&stream, remoteHost, remotePort);
		stream.rewind();
		char* p = new char[size + 1];
		stream.readRaw(p, size);
		p[size] = 0;
		hstr result = p;
		delete[] p;
		return result;
	}

	bool UdpSocket::startReceiveAsync(int maxPackages)
	{
		return this->_startReceiveAsync(maxPackages);
	}

	void UdpSocket::_activateConnection(Host remoteHost, unsigned short remotePort, Host localHost, unsigned short localPort)
	{
		SocketBase::_activateConnection(remoteHost, remotePort, localHost, localPort);
		this->socket->setRemoteAddress(this->lastError, remoteHost, remotePort);
	}

	bool UdpSocket::broadcast(harray<NetworkAdapter> adapters, unsigned short remotePort, hstream* stream, int count)
	{
		if (!this->_checkSendParameters(stream, count))
		{
			return false;
		}
		std::unique_lock lock(this->mutexState);
		if (!this->_canSend(this->state))
		{
			return false;
		}
		this->state = (this->state == State::Receiving ? State::SendingReceiving : State::Sending);
		lock.unlock();
		bool result = this->socket->broadcast(this->lastError, adapters, remotePort, stream, count);
		lock.lock();
		this->state = (this->state == State::SendingReceiving ? State::Receiving : this->idleState);
		return result;
	}

	bool UdpSocket::broadcast(unsigned short remotePort, hstream* stream, int count)
	{
		return this->broadcast(PlatformSocket::getNetworkAdapters(this->lastError), remotePort, stream, count);
	}

	bool UdpSocket::broadcast(harray<NetworkAdapter> adapters, unsigned short remotePort, chstr data)
	{
		hstream stream;
		stream.write(data);
		stream.rewind();
		return this->broadcast(adapters, remotePort, &stream, (int)stream.size());
	}

	bool UdpSocket::broadcast(unsigned short remotePort, chstr data)
	{
		hstream stream;
		stream.write(data);
		stream.rewind();
		return this->broadcast(PlatformSocket::getNetworkAdapters(this->lastError), remotePort, &stream, (int)stream.size());
	}

	bool UdpSocket::broadcastAsync(harray<NetworkAdapter> adapters, unsigned short remotePort, hstream* stream, int count)
	{
		if (!this->_checkSendParameters(stream, count))
		{
			return false;
		}
		std::scoped_lock lock(this->mutexState, this->broadcaster->resultMutex);
		if (!this->_canSend(this->state))
		{
			return false;
		}
		this->state = (this->state == State::Receiving ? State::SendingReceiving : State::Sending);
		this->broadcaster->result = State::Running;
		this->broadcaster->stream->clear();
		this->broadcaster->stream->writeRaw(*stream, (int)hlimitUpper((int64_t)count, stream->size() - stream->position()));
		this->broadcaster->stream->rewind();
		this->broadcaster->adapters = adapters;
		this->broadcaster->remotePort = remotePort;
		this->broadcaster->start();
		return true;
	}

	bool UdpSocket::broadcastAsync(unsigned short remotePort, hstream* stream, int count)
	{
		return this->broadcastAsync(PlatformSocket::getNetworkAdapters(this->lastError), remotePort, stream, count);
	}

	bool UdpSocket::broadcastAsync(harray<NetworkAdapter> adapters, unsigned short remotePort, chstr data)
	{
		hstream stream;
		stream.write(data);
		stream.rewind();
		return this->broadcastAsync(adapters, remotePort, &stream, (int)stream.size());
	}

	bool UdpSocket::broadcastAsync(unsigned short remotePort, chstr data)
	{
		hstream stream;
		stream.write(data);
		stream.rewind();
		return this->broadcastAsync(PlatformSocket::getNetworkAdapters(this->lastError), remotePort, &stream, (int)stream.size());
	}

	bool UdpSocket::_canSetDestination(State state) const
	{
		return _checkState(state, State::allowedSetDestinationStates, "set destination");
	}

	bool UdpSocket::_canJoinMulticastGroup(State state) const
	{
		return _checkState(state, State::allowedJoinMulticastGroupStates, "join multicast group");
	}

	bool UdpSocket::_canLeaveMulticastGroup(State state) const
	{
		return _checkState(state, State::allowedLeaveMulticastGroupStates, "leave multicast group");
	}

}
