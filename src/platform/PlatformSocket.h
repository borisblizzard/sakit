/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_PLATFORM_SOCKET_H
#define SAKIT_PLATFORM_SOCKET_H

#define __HL_INCLUDE_PLATFORM_HEADERS
#include <hltypes/hplatform.h>
#include <mutex>
#ifdef __APPLE__
#include <netinet/in.h>
#endif

#include <hltypes/harray.h>
#include <hltypes/hltypesUtil.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>
#include <hltypes/hthread.h>

#include "sakit/Host.h"
#include "sakit/NetworkAdapter.h"
#include "sakit/State.h"

#define NO_SOCKET ((unsigned int)-1)

namespace sakit
{
	class Socket;

	class PlatformSocket
	{
	public:
		PlatformSocket();
		~PlatformSocket();

		HL_DEFINE_IS(connected, Connected);
		HL_DEFINE_ISSET(connectionLess, ConnectionLess);

		bool tryCreateSocket(hstr& error);
		bool setRemoteAddress(hstr& error, Host remoteHost, unsigned short remotePort);
		bool setLocalAddress(hstr& error, Host localHost, unsigned short localPort);
		bool connect(hstr& error, Host remoteHost, unsigned short remotePort, Host& localHost, unsigned short& localPort, float timeout, float retryFrequency);
		/// @note Since binding can be done on "any IP" and "any port", the set values are returned.
		bool bind(hstr& error, Host localHost, unsigned short& localPort);
		bool disconnect();
		bool send(hstr& error, hstream* stream, int& sent, int& count);
		bool receive(hstr& error, hstream* stream, int& maxCount, std::mutex* mutex = nullptr);
		bool receiveFrom(hstr& error, hstream* stream, Host& remoteHost, unsigned short& remotePort);
		bool listen(hstr& error);
		bool accept(hstr& error, Socket* socket);

		bool broadcast(hstr& error, const harray<NetworkAdapter>& adapters, unsigned short remotePort, hstream* stream, int count);
		bool joinMulticastGroup(hstr& error, Host interfaceHost, Host groupAddress);
		bool leaveMulticastGroup(hstr& error, Host interfaceHost, Host groupAddress);

		bool setNagleAlgorithmActive(hstr& error, bool value);
		bool setMulticastInterface(hstr& error, Host interfaceHost);
		bool setMulticastTtl(hstr& error, int value);
		bool setMulticastLoopback(hstr& error, bool value);

		static Host resolveHost(hstr& error, Host domain);
		static Host resolveIp(hstr& error, Host ip);
		static unsigned short resolveServiceName(hstr& error, chstr serviceName);
		static harray<NetworkAdapter> getNetworkAdapters(hstr& error);
		
		static void platformInit();
		static void platformDestroy();

	protected:
		bool connected = false;
		bool connectionLess = false;
		char* receiveBuffer = nullptr;
		int bufferSize = 0;

		unsigned int sock = NO_SOCKET;
		struct addrinfo* socketInfo = nullptr;
		struct addrinfo* localInfo = nullptr;
		struct addrinfo* remoteInfo = nullptr;
		struct sockaddr_storage* address = nullptr;

		bool _setAddress(hstr& error, Host& host, unsigned short& port, addrinfo** info);
		void _clearAddrinfo(addrinfo** info);
		bool _runGetaddrinfo(hstr& error, const char* host, const char* port, addrinfo** info);
		bool _checkReceivedCount(hstr& error, unsigned long* receivedCount);
		bool _checkResult(hstr& error, int result, chstr functionName, bool disconnectOnError = true);
		void _getLocalHostPort(Host& host, unsigned short& port) const;

		bool _setNonBlocking(bool value);

		static bool _printLastError(hstr& error, chstr basicMessage, int code = 0);

	};

}
#endif
