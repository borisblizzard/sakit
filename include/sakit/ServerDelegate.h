/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_SERVER_DELEGATE_H
#define SAKIT_SERVER_DELEGATE_H

#include "sakit/BinderDelegate.h"
#include "sakit/Host.h"
#include "sakit/sakitExport.h"

namespace sakit
{
	class Server;
	class Socket;

	class sakitExport ServerDelegate : public BinderDelegate
	{
	public:
		ServerDelegate();

		virtual void onStopped(Server* server);
		virtual void onStartFailed(Server* server);

	};

}
#endif
