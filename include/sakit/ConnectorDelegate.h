/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_CONNECTOR_DELEGATE_H
#define SAKIT_CONNECTOR_DELEGATE_H

#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/Host.h"
#include "sakit/sakitExport.h"

namespace sakit
{
	class Connector;

	class sakitExport ConnectorDelegate
	{
	public:
		ConnectorDelegate();
		virtual ~ConnectorDelegate();

		virtual void onConnected(Connector* connector, const Host& remoteHost, unsigned short remotePort);
		virtual void onDisconnected(Connector* connector, const Host& remoteHost, unsigned short remotePort);
		virtual void onConnectFailed(Connector* connector, const Host& remoteHost, unsigned short remotePort);
		virtual void onDisconnectFailed(Connector* connector, const Host& remoteHost, unsigned short remotePort);

	};

}
#endif
