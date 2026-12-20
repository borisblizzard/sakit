/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_BROADCASTER_THREAD_H
#define SAKIT_BROADCASTER_THREAD_H

#include <hltypes/hltypesUtil.h>
#include <hltypes/hstream.h>

#include "sakit/NetworkAdapter.h"
#include "sakit/Socket.h"

#include "thread/WorkerThread.h"

namespace sakit
{
	class PlatformSocket;
	class Socket;

	class BroadcasterThread : public WorkerThread
	{
	public:
		friend class UdpSocket;

		BroadcasterThread(PlatformSocket* socket);
		~BroadcasterThread();

	protected:
		hstream* stream = nullptr;
		harray<NetworkAdapter> adapters;
		unsigned short remotePort = 0;

		void _updateProcess() override;

	};

}
#endif
