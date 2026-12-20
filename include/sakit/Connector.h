/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_CONNECTOR_H
#define SAKIT_CONNECTOR_H

#include <mutex>

#include "sakit/sakitExport.h"
#include "sakit/State.h"

namespace sakit
{
	class ConnectorDelegate;
	class ConnectorThread;
	class Host;
	class PlatformSocket;

	class sakitExport Connector
	{
	public:
		virtual ~Connector();

		bool isConnecting();
		bool isConnected();
		bool isDisconnecting();

		bool connect(Host remoteHost, unsigned short remotePort);
		bool disconnect();

		bool connectAsync(Host remoteHost, unsigned short remotePort);
		bool disconnectAsync();

	protected:
		Connector(PlatformSocket* socket, ConnectorDelegate* connectorDelegate);

		virtual hstr& _getLastError() = 0;

		void _integrate(State* stateValue, std::mutex* mutexStateValue, Host* remoteHost, unsigned short* remotePort, Host* localHost, unsigned short* localPort, float* timeout, float* retryFrequency);
		void _update(float timeDelta = 0.0f);

		bool _canConnect(State state) const;
		bool _canDisconnect(State state) const;

	private:
		Connector(const Connector& other) = delete;

		PlatformSocket* _socket = nullptr;
		State* _state = nullptr;
		std::mutex* _mutexState = nullptr;
		Host* _remoteHost = nullptr;
		unsigned short* _remotePort = nullptr;
		Host* _localHost = nullptr;
		unsigned short* _localPort = nullptr;
		float* _timeout = nullptr;
		float* _retryFrequency = nullptr;
		ConnectorThread* _thread = nullptr;
		ConnectorDelegate* _connectorDelegate = nullptr;

	};

}
#endif
