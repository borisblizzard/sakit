/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_UDP_SERVER_H
#define SAKIT_UDP_SERVER_H

#include "sakit/sakitExport.h"
#include "sakit/Server.h"
#include "sakit/Socket.h"

namespace sakit
{
	class UdpServerDelegate;
	class UdpServerThread;
	class UdpSocket;

	class sakitExport UdpServer : public Server
	{
	public:
		UdpServer(UdpServerDelegate* serverDelegate);
		~UdpServer();

		void update(float timeDelta = 0.0f) override;

		bool receive(hstream* stream, Host& remoteHost, unsigned short& remotePort);

	protected:
		UdpServerThread* udpServerThread = nullptr;
		UdpServerDelegate* udpServerDelegate = nullptr;

	private:
		UdpServer(const UdpServer& other) = delete;

	};

}
#endif
