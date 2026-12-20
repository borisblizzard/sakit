/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_CONNECTOR_THREAD_H
#define SAKIT_CONNECTOR_THREAD_H

#include <mutex>

#include <hltypes/hltypesUtil.h>
#include <hltypes/hstream.h>

#include "sakit/Host.h"
#include "sakit/State.h"

#include "thread/TimedThread.h"

namespace sakit
{
	class PlatformSocket;
	class Connector;

	class ConnectorThread : public TimedThread
	{
	public:
		friend class Connector;

		ConnectorThread(PlatformSocket* socket, float* timeout, float* retryFrequency);

	protected:
		State state = State::Idle;
		Host localHost;
		unsigned short localPort = 0;

		void _updateConnecting();
		void _updateDisconnecting();
		void _updateProcess() override;

	};

}
#endif
