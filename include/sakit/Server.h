/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_SERVER_H
#define SAKIT_SERVER_H

#include <hltypes/hltypesUtil.h>

#include "sakit/Base.h"
#include "sakit/Binder.h"
#include "sakit/Host.h"
#include "sakit/sakitExport.h"
#include "sakit/State.h"

namespace sakit
{
	class ServerDelegate;
	class WorkerThread;

	class sakitExport Server : public Base, public Binder
	{
	public:
		~Server();

		bool isRunning();

		void update(float timeDelta = 0.0f) override;

		bool startAsync();
		bool stopAsync();

	protected:
		WorkerThread* serverThread = nullptr;

		Server(ServerDelegate* serverDelegate);

		hstr& _getLastError() override;

		bool _canStart(State state) const;
		bool _canStop(State state) const;

	private:
		Server(const Server& other) = delete;

		ServerDelegate* serverDelegate = nullptr;

	};

}
#endif
