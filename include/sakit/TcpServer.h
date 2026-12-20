/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_TCP_SERVER_H
#define SAKIT_TCP_SERVER_H

#include "sakit/sakitExport.h"
#include "sakit/Server.h"

namespace sakit
{
	class TcpServerDelegate;
	class TcpServerThread;
	class TcpSocket;
	class TcpSocketDelegate;

	class sakitExport TcpServer : public Server
	{
	public:
		TcpServer(TcpServerDelegate* serverDelegate, TcpSocketDelegate* acceptedDelegate);
		~TcpServer();

		/// @return The sockets that are still connected.
		harray<TcpSocket*> deleteDisconnectedSockets();

		void update(float timeDelta = 0.0f) override;

		TcpSocket* accept();

	protected:
		harray<TcpSocket*> sockets;
		TcpServerThread* tcpServerThread = nullptr;
		TcpServerDelegate* tcpServerDelegate = nullptr;
		TcpSocketDelegate* acceptedDelegate = nullptr;

		void _updateSockets();

	private:
		TcpServer(const TcpServer& other) = delete;

	};

}
#endif
