/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_SOCKET_H
#define SAKIT_SOCKET_H

#include <mutex>

#include <hltypes/hltypesUtil.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>
#include <hltypes/hthread.h>

#include "sakit/sakitExport.h"
#include "sakit/SocketBase.h"
#include "sakit/State.h"

namespace sakit
{
	class ReceiverThread;
	class SenderThread;
	class SocketDelegate;

	class sakitExport Socket : public SocketBase
	{
	public:
		~Socket();

		bool isSending();
		bool isReceiving();

		void update(float timeDelta) override;

		int send(hstream* stream, int count = INT_MAX);
		int send(chstr data);

		bool sendAsync(hstream* stream, int count = INT_MAX);
		bool sendAsync(chstr data);
		bool stopReceive();
		bool stopReceiveAsync();

	protected:
		SocketDelegate* socketDelegate = nullptr;
		SenderThread* sender = nullptr;
		ReceiverThread* receiver = nullptr;
		State idleState = State::Idle;

		Socket(SocketDelegate* socketDelegate, const State& idleState);

		int _send(hstream* stream, int count) override;
		bool _prepareReceive(hstream* stream);
		int _finishReceive(int result);
		bool _startReceiveAsync(int maxValue);

		void _updateSending();
		virtual void _updateReceiving() = 0;

		bool _checkStartReceiveStatus(State receiverState);

		bool _canSend(State state) const;
		bool _canReceive(State state) const;
		bool _canStopReceive(State state) const;
		bool _checkSendParameters(hstream* stream, int count);
		bool _checkReceiveParameters(hstream* stream);

	private:
		Socket(const Socket& other) = delete;

	};

}
#endif
