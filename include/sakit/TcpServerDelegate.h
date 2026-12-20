/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_TCP_SERVER_DELEGATE_H
#define SAKIT_TCP_SERVER_DELEGATE_H

#include "sakit/sakitExport.h"
#include "sakit/ServerDelegate.h"

namespace sakit
{
	class TcpServer;
	class TcpSocket;

	class sakitExport TcpServerDelegate : public ServerDelegate
	{
	public:
		TcpServerDelegate();

		virtual void onAccepted(TcpServer* server, TcpSocket* socket);

	};

}
#endif
