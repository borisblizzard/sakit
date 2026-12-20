/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_UDP_RECEIVER_THREAD_H
#define SAKIT_UDP_RECEIVER_THREAD_H

#include <hltypes/harray.h>
#include <hltypes/hstream.h>

#include "sakit/Host.h"

#include "thread/ReceiverThread.h"

namespace sakit
{
	class PlatformSocket;
	class UdpSocket;

	class UdpReceiverThread : public ReceiverThread
	{
	public:
		friend class UdpSocket;

		UdpReceiverThread(PlatformSocket* socket, float* timeout, float* retryFrequency);
		~UdpReceiverThread();

	protected:
		harray<Host> remoteHosts;
		harray<unsigned short> remotePorts;
		harray<hstream*> streams;
		std::mutex streamsMutex;

		void _updateProcess() override;

	};

}
#endif
