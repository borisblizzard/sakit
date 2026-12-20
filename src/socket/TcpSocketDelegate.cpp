/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include "sakit/TcpSocketDelegate.h"

namespace sakit
{
	TcpSocketDelegate::TcpSocketDelegate() :
		SocketDelegate(),
		ConnectorDelegate()
	{
	}

	void TcpSocketDelegate::onReceived(TcpSocket* socket, hstream* stream)
	{
	}

	void TcpSocketDelegate::onReceiveFailed(TcpSocket* socket)
	{
	}

}
