/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_TCP_RECEIVER_THREAD_H
#define SAKIT_TCP_RECEIVER_THREAD_H

#include <mutex>

#include <hltypes/hltypesUtil.h>
#include <hltypes/hstream.h>

#include "sakit/Socket.h"

#include "thread/ReceiverThread.h"

namespace sakit
{
	class PlatformSocket;
	class TcpSocket;

	class TcpReceiverThread : public ReceiverThread
	{
	public:
		friend class TcpSocket;

		TcpReceiverThread(PlatformSocket* socket, float* timeout, float* retryFrequency);
		~TcpReceiverThread();

	protected:
		hstream* stream = nullptr;
		std::mutex streamMutex;

		void _updateProcess() override;

	};

}
#endif
