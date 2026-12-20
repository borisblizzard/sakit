/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_UDP_SOCKET_DELEGATE_H
#define SAKIT_UDP_SOCKET_DELEGATE_H

#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/BinderDelegate.h"
#include "sakit/Host.h"
#include "sakit/sakitExport.h"
#include "sakit/SocketDelegate.h"

namespace sakit
{
	class UdpSocket;

	class sakitExport UdpSocketDelegate : public SocketDelegate, public BinderDelegate
	{
	public:
		UdpSocketDelegate();

		virtual void onReceived(UdpSocket* socket, const Host& remoteHost, unsigned short remotePort, hstream* stream);

		virtual void onBroadcastFinished(UdpSocket* socket);
		virtual void onBroadcastFailed(UdpSocket* socket);

	};

}
#endif
