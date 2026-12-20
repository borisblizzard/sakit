/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_UDP_SERVER_DELEGATE_H
#define SAKIT_UDP_SERVER_DELEGATE_H

#include <hltypes/hstream.h>

#include "sakit/sakitExport.h"
#include "sakit/ServerDelegate.h"

namespace sakit
{
	class UdpServer;
	class UdpSocket;

	class sakitExport UdpServerDelegate : public ServerDelegate
	{
	public:
		UdpServerDelegate();

		virtual void onReceived(UdpServer* server, const Host& remoteHost, unsigned short remotePort, hstream* stream);

	};

}
#endif
