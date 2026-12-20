/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_TCP_SERVER_THREAD_H
#define SAKIT_TCP_SERVER_THREAD_H

#include <hltypes/harray.h>
#include <hltypes/hltypesUtil.h>

#include "sakit/Server.h"

#include "thread/TimedThread.h"

namespace sakit
{
	class PlatformSocket;
	class TcpServer;
	class TcpSocket;
	class TcpSocketDelegate;

	class TcpServerThread : public TimedThread
	{
	public:
		friend class TcpServer;

		TcpServerThread(PlatformSocket* socket, TcpSocketDelegate* acceptedDelegate, float* timeout, float* retryFrequency);
		~TcpServerThread();

	protected:
		TcpSocketDelegate* acceptedDelegate = nullptr;
		harray<TcpSocket*> sockets;
		std::mutex socketsMutex;

		void _updateProcess() override;

	};

}
#endif
