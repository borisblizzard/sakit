/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hlog.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/sakit.h"
#include "sakit/Socket.h"
#include "sakit/SocketDelegate.h"
#include "sakit/State.h"

#include "platform/PlatformSocket.h"
#include "sakitUtil.h"
#include "thread/ReceiverThread.h"
#include "thread/SenderThread.h"

namespace sakit
{
	Socket::Socket(SocketDelegate* socketDelegate, const State& idleState) :
		SocketBase(),
		socketDelegate(socketDelegate),
		sender(new SenderThread(this->socket, &this->timeout, &this->retryFrequency)),
		idleState(idleState)
	{
	}

	Socket::~Socket()
	{
		this->sender->join();
		delete this->sender;
		if (this->receiver != nullptr)
		{
			this->receiver->join();
			delete this->receiver;
		}
	}

	bool Socket::isSending()
	{
		std::scoped_lock lock(this->mutexState);
		return (this->state == State::Sending || this->state == State::SendingReceiving);
	}

	bool Socket::isReceiving()
	{
		std::scoped_lock lock(this->mutexState);
		return (this->state == State::Receiving || this->state == State::SendingReceiving);
	}

	void Socket::update(float timeDelta)
	{
		this->_updateSending();
		this->_updateReceiving();
	}

	void Socket::_updateSending()
	{
		int sentCount = 0;
		State result = State::Running;
		{
			std::unique_lock stateLock(this->mutexState);
			std::unique_lock threadResultLock(this->sender->resultMutex);
			{
				std::scoped_lock threadSentCountLock(this->sender->sentCountMutex);
				if (this->sender->sentCount > 0)
				{
					sentCount = this->sender->sentCount;
					this->sender->sentCount = 0;
				}
			}
			result = this->sender->result;
			if (result == State::Running || result == State::Idle)
			{
				threadResultLock.unlock();
				stateLock.unlock();
				if (sentCount > 0)
				{
					this->socketDelegate->onSent(this, sentCount);
				}
				return;
			}
			this->sender->result = State::Idle;
			this->state = (this->state == State::SendingReceiving ? State::Receiving : this->idleState);
			if (this->sender->lastError != "")
			{
				this->lastError = this->sender->lastError;
				this->sender->lastError = "";
			}
		}
		if (sentCount > 0)
		{
			this->socketDelegate->onSent(this, sentCount);
		}
		// delegate calls
		if (result == State::Finished)
		{
			this->socketDelegate->onSendFinished(this);
		}
		else if (result == State::Failed)
		{
			this->socketDelegate->onSendFailed(this);
		}
	}

	int Socket::send(hstream* stream, int count)
	{
		return this->_send(stream, count);
	}

	int Socket::send(chstr data)
	{
		return SocketBase::_send(data);
	}
	
	bool Socket::sendAsync(chstr data)
	{
		hstream stream;
		stream.write(data);
		stream.rewind();
		return this->sendAsync(&stream, (int)stream.size());
	}

	int Socket::_send(hstream* stream, int count)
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
		int result = this->_sendDirect(stream, count);
		lock.lock();
		this->state = (this->state == State::SendingReceiving ? State::Receiving : this->idleState);
		return result;
	}

	bool Socket::sendAsync(hstream* stream, int count)
	{
		if (!this->_checkSendParameters(stream, count))
		{
			return false;
		}
		std::scoped_lock lock(this->mutexState, this->sender->resultMutex);
		if (!this->_canSend(this->state))
		{
			return false;
		}
		this->state = (this->state == State::Receiving ? State::SendingReceiving : State::Sending);
		this->sender->result = State::Running;
		this->sender->stream->clear();
		this->sender->stream->writeRaw(*stream, (int)hlimitUpper((int64_t)count, stream->size() - stream->position()));
		this->sender->stream->rewind();
		this->sender->start();
		return true;
	}

	bool Socket::_prepareReceive(hstream* stream)
	{
		bool result = false;
		if (this->_checkReceiveParameters(stream))
		{
			std::scoped_lock lock(this->mutexState);
			result = this->_canReceive(this->state);
			if (result)
			{
				this->state = (this->state == State::Sending ? State::SendingReceiving : State::Receiving);
			}
		}
		return result;
	}

	int Socket::_finishReceive(int result)
	{
		std::scoped_lock lock(this->mutexState);
		this->state = (this->state == State::SendingReceiving ? State::Sending : this->idleState);
		return result;
	}

	bool Socket::_startReceiveAsync(int maxValue)
	{
		std::scoped_lock lock(this->mutexState, this->receiver->resultMutex);
		if (!this->_canReceive(this->state))
		{
			return false;
		}
		this->state = (this->state == State::Sending ? State::SendingReceiving : State::Receiving);
		this->receiver->result = State::Running;
		this->receiver->maxValue = maxValue;
		this->receiver->start();
		return true;
	}

	bool Socket::stopReceive()
	{
		if (!this->stopReceiveAsync())
		{
			return false;
		}
		this->receiver->join();
		this->_updateReceiving();
		return true;
	}
	
	bool Socket::stopReceiveAsync()
	{
		std::scoped_lock lock(this->mutexState);
		if (!this->_canStopReceive(this->state))
		{
			return false;
		}
		this->receiver->executing = false;
		return true;
	}

	bool Socket::_checkStartReceiveStatus(State receiverState)
	{
		if (receiverState == State::Running)
		{
			hlog::warn(logTag, "Cannot start receiving, already receiving!");
			return false;
		}
		return true;
	}

	bool Socket::_canSend(State state) const
	{
		harray<State> allowed = State::allowedSendStatesBasic + this->idleState;
		return _checkState(state, allowed, "send");
	}

	bool Socket::_canReceive(State state) const
	{
		harray<State> allowed = State::allowedReceiveStatesBasic + this->idleState;
		return _checkState(state, allowed, "receive");
	}

	bool Socket::_canStopReceive(State state) const
	{
		return _checkState(state, State::allowedStopReceiveStates, "stop receiving");
	}

	bool Socket::_checkSendParameters(hstream* stream, int count)
	{
		if (stream == nullptr)
		{
			hlog::warn(logTag, "Cannot send, stream is nullptr!");
			return false;
		}
		if (stream->size() == 0)
		{
			hlog::warn(logTag, "Cannot send, no data to send!");
			return false;
		}
		if (count == 0)
		{
			hlog::warn(logTag, "Cannot send, count is 0!");
			return false;
		}
		return true;
	}

	bool Socket::_checkReceiveParameters(hstream* stream)
	{
		if (stream == nullptr)
		{
			hlog::warn(logTag, "Cannot receive, stream is nullptr!");
			return false;
		}
		return true;
	}

}
