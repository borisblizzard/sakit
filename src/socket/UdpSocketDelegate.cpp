/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include "sakit/UdpSocketDelegate.h"

namespace sakit
{
	UdpSocketDelegate::UdpSocketDelegate() :
		SocketDelegate(),
		BinderDelegate()
	{
	}

	void UdpSocketDelegate::onReceived(UdpSocket* socket, const Host& remoteHost, unsigned short remotePort, hstream* stream)
	{
	}

	void UdpSocketDelegate::onBroadcastFinished(UdpSocket* socket)
	{
	}

	void UdpSocketDelegate::onBroadcastFailed(UdpSocket* socket)
	{
	}

}
