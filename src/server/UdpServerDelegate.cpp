/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include "sakit/UdpServerDelegate.h"

namespace sakit
{
	UdpServerDelegate::UdpServerDelegate() :
		ServerDelegate()
	{
	}

	void UdpServerDelegate::onReceived(UdpServer* server, const Host& remoetHost, unsigned short remotePort, hstream* stream)
	{
	}

}
