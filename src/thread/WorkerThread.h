/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_WORKER_THREAD_H
#define SAKIT_WORKER_THREAD_H

#include <mutex>

#include <hltypes/hltypesUtil.h>
#include <hltypes/hstream.h>
#include <hltypes/hthread.h>

#include "sakit/Host.h"
#include "sakit/SocketBase.h"
#include "sakit/State.h"

namespace sakit
{
	class PlatformSocket;
	class Server;
	class Socket;
	class TcpSocket;
	class UdpSocket;
	
	class WorkerThread : public hthread
	{
	public:
		friend class Server;
		friend class Socket;
		friend class TcpSocket;
		friend class UdpSocket;

		WorkerThread(PlatformSocket* socket);

	protected:
		State result = State::Idle;
		PlatformSocket* socket = nullptr;
		Host host;
		unsigned short port = 0;
		hstr lastError;
		std::mutex resultMutex;

		virtual void _updateProcess() = 0;

		static void process(hthread* thread);

	};

}
#endif
