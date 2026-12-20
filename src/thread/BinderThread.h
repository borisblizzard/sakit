/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_BINDER_THREAD_H
#define SAKIT_BINDER_THREAD_H

#include <mutex>

#include <hltypes/hltypesUtil.h>
#include <hltypes/hstream.h>

#include "sakit/Server.h"
#include "sakit/State.h"

#include "thread/WorkerThread.h"

namespace sakit
{
	class Binder;
	class PlatformSocket;

	class BinderThread : public WorkerThread
	{
	public:
		friend class Binder;

		BinderThread(PlatformSocket* socket);

	protected:
		State state = State::Idle;

		void _updateBinding();
		void _updateUnbinding();
		void _updateProcess() override;

	};

}
#endif
