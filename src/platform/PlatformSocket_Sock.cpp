/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <stdint.h>
#include <stdlib.h>
#ifdef __APPLE__
#include <memory.h>
#include <netinet/tcp.h>
#include <TargetConditionals.h>
#define IN_ADDRT_T_TYPECAST (in_addr_t)
#else
#define IN_ADDRT_T_TYPECAST
#endif

#ifdef _WIN32
#define _WIN32_WINNT 0x602

typedef int socklen_t;

#include <winsock2.h>
#include <ws2tcpip.h>
#include <Iphlpapi.h>
#else
#include <sys/time.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <sys/ioctl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#ifndef __ANDROID__
#include <ifaddrs.h>
#else
#include "ifaddrs_android.h"
#endif
#include <unistd.h>
#include <fcntl.h>
#include <netdb.h>
#include <errno.h>

extern int h_errno;

#define SOCKET unsigned int
#define ioctlsocket ioctl
#define closesocket close
#define INVALID_SOCKET -1
#define SOCKET_ERROR -1
#define SD_SEND SHUT_WR
#define SD_BOTH SHUT_RDWR

#define socketret_t ssize_t
#define opt_t int
#define optlen_t socklen_t
#define CONNECT_WOULD_BLOCK EINPROGRESS
#define EWOULDBLOCK EAGAIN
#endif

#include <hltypes/hlog.h>
#include <hltypes/hltypesUtil.h>
#include <hltypes/hstream.h>
#include <hltypes/hstring.h>

#include "sakit/Host.h"
#include "sakit/sakit.h"
#include "sakit/Server.h"
#include "sakit/Socket.h"

#include "platform/PlatformSocket.h"
#include "sakitUtil.h"

#ifdef _IOS
	#define FAMILY_INET AF_INET6
	#define FAMILY_CONNECT_INET AF_INET
	#define _USE_FALLBACK
#elif !defined(__ANDROID__)
	#define FAMILY_INET AF_INET6
	#define FAMILY_CONNECT_INET AF_INET
	#define _USE_FALLBACK
#else
	#define FAMILY_INET PF_INET
	#define FAMILY_CONNECT_INET PF_INET
#endif

namespace sakit
{
	// even though by standard definition these functions should be thread-safe, practice has shown otherwise
	static std::mutex mutexGetaddrinfo;
	static std::mutex mutexFreeaddrinfo;
	static std::mutex mutexGetnameinfo;
	static std::mutex mutexGetsockname;

	// utility functions
#ifdef _WIN32
	#define __gai_strerror(str) hstr::fromUnicode(gai_strerrorW(str))
#else
	#define __gai_strerror(x) hstr(gai_strerror(x))
#endif

	// wrappers for thread-unsafe functions
	static std::mutex mutexInetPton;
	static std::mutex mutexInetNtoa;
	static std::mutex mutexInetAddr;
	static std::mutex mutexHtons;
	static std::mutex mutexNtohs;

	// currently unused
	/*
	inline static int __inet_pton(int family, const char* src, void* dest)
	{
		std::scoped_lock lock(mutexInetPton);
		return inet_pton(family, src, dest);
	}
	*/

	inline char* __inet_ntoa(struct in_addr in)
	{
		std::scoped_lock lock(mutexInetNtoa);
		return inet_ntoa(in);
	}

	inline unsigned long __inet_addr(const char* cp)
	{
		std::scoped_lock lock(mutexInetAddr);
		return inet_addr(cp);
	}

	inline unsigned short __htons(unsigned hostshort)
	{
		std::scoped_lock lock(mutexHtons);
		return htons(hostshort);
	}

	inline unsigned short __ntohs(unsigned netshort)
	{
		std::scoped_lock lock(mutexNtohs);
		return ntohs(netshort);
	}

	// normal methods

	void PlatformSocket::platformInit()
	{
#ifdef _WIN32
		WSADATA wsaData;
		int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
		if (result != 0)
		{
			hlog::error(logTag, "Error: " + hstr(result));
		}
#endif
	}

	void PlatformSocket::platformDestroy()
	{
#ifdef _WIN32
		int result = WSACleanup();
		if (result != 0)
		{
			hlog::error(logTag, "Error: " + hstr(result));
		}
#endif
	}

	PlatformSocket::PlatformSocket() :
		receiveBuffer(new char[sakit::bufferSize]),
		bufferSize(sakit::bufferSize),
		socketInfo(new addrinfo())
	{
		memset(this->receiveBuffer, 0, this->bufferSize);
		memset(this->socketInfo, 0, sizeof(addrinfo));
	}

	PlatformSocket::~PlatformSocket()
	{
		this->disconnect();
		delete[] this->receiveBuffer;
		delete this->socketInfo;
	}

	bool PlatformSocket::_setNonBlocking(bool value)
	{
		// set to blocking or non-blocking
		int setValue = (value ? 1 : 0);
		hstr unusedError;
		return this->_checkResult(unusedError, ioctlsocket(this->sock, FIONBIO, (unsigned long*)&setValue), "ioctlsocket()");
	}

	bool PlatformSocket::tryCreateSocket(hstr& error)
	{
		if (this->sock == NO_SOCKET)
		{
			this->connected = true;
			this->sock = (unsigned int)socket(this->socketInfo->ai_family, this->socketInfo->ai_socktype, this->socketInfo->ai_protocol);
			return this->_checkResult(error, this->sock, "socket()");
		}
		return true;
	}

	bool PlatformSocket::setRemoteAddress(hstr& error, Host remoteHost, unsigned short remotePort)
	{
		return this->_setAddress(error, remoteHost, remotePort, &this->remoteInfo);
	}

	bool PlatformSocket::setLocalAddress(hstr& error, Host localHost, unsigned short localPort)
	{
		return this->_setAddress(error, localHost, localPort, &this->localInfo);
	}

	bool PlatformSocket::_setAddress(hstr& error, Host& host, unsigned short& port, addrinfo** info)
	{
		this->_clearAddrinfo(info);
		this->socketInfo->ai_family = FAMILY_INET;
		this->socketInfo->ai_socktype = (!this->connectionLess ? SOCK_STREAM : SOCK_DGRAM);
		this->socketInfo->ai_protocol = IPPROTO_IP;
		this->socketInfo->ai_flags = 0;
		if (!this->_runGetaddrinfo(error, host.toString().cStr(), hstr(port).cStr(), info))
		{
			this->disconnect();
			return false;
		}
		this->socketInfo->ai_family = (*info)->ai_family;
		this->socketInfo->ai_socktype = (*info)->ai_socktype;
		this->socketInfo->ai_protocol = (*info)->ai_protocol;
		return true;
	}

	void PlatformSocket::_clearAddrinfo(addrinfo** info)
	{
		if (*info != nullptr)
		{
			std::scoped_lock freeaddrinfoLock(mutexFreeaddrinfo);
			freeaddrinfo(*info);
			*info = nullptr;
		}
	}

	bool PlatformSocket::_runGetaddrinfo(hstr& error, const char* host, const char* port, addrinfo** info)
	{
		int result = 0;
		{
			std::scoped_lock getaddrinfoLock(mutexGetaddrinfo);
			result = getaddrinfo(host, port, this->socketInfo, info);
#ifdef _USE_FALLBACK
			if (result != 0)
			{
				this->socketInfo->ai_family = AF_INET;
				result = getaddrinfo(host, port, this->socketInfo, info);
			}
#endif
		}
		if (result != 0)
		{
			error = "getaddrinfo() " + __gai_strerror(result) + " (No Internet connection?)";
			hlog::error(logTag, error);
			return false;
		}
		return true;
	}

	bool PlatformSocket::connect(hstr& error, Host remoteHost, unsigned short remotePort, Host& localHost, unsigned short& localPort, float timeout, float retryFrequency)
	{
		if (!this->setRemoteAddress(error, remoteHost, remotePort))
		{
			return false;
		}
		if (!this->tryCreateSocket(error))
		{
			return false;
		}
		if (this->connectionLess)
		{
			return true;
		}
		if (!this->setNagleAlgorithmActive(error, false))
		{
			return false;
		}
		this->_setNonBlocking(true);
		int result = ::connect(this->sock, this->remoteInfo->ai_addr, (int)this->remoteInfo->ai_addrlen);
		this->_setNonBlocking(false);
		if (result != 0) // uses non-blocking
		{
			if (PlatformSocket::_printLastError(error, "connect()")) // failed and actual error
			{
				this->disconnect();
				return false;
			}
			// non-blocking mode, use select to check when it finally worked
			double sec = (double)timeout;
			timeval interval = {0, 1};
			interval.tv_sec = (long)sec;
			if (sec != (int)sec)
			{
#ifdef __APPLE__
				interval.tv_usec = (int)((sec - (int)sec) * 1000000);
#else
				interval.tv_usec = (long)((sec - (int)sec) * 1000000);
#endif
			}
			fd_set writeSet;
			FD_ZERO(&writeSet);
			FD_SET(this->sock, &writeSet);
			result = select(this->sock + 1, nullptr, &writeSet, nullptr, &interval);
			if (result == 0)
			{
				error = "Unable to connect, timed out.";
				hlog::error(logTag, error);
				this->disconnect();
				return false;
			}
			if (!this->_checkResult(error, result, "select()"))
			{
				return false;
			}
			int errorCode;
			socklen_t size = sizeof(errorCode);
			result = getsockopt(this->sock, SOL_SOCKET, SO_ERROR, (char*)&errorCode, &size);
			if (!this->_checkResult(error, result, "getsockopt()"))
			{
				return false;
			}
			if (PlatformSocket::_printLastError(error, "", errorCode))
			{
				this->disconnect();
				return false;
			}
		}
		this->_getLocalHostPort(localHost, localPort);
		return true;
	}

	bool PlatformSocket::bind(hstr& error, Host localHost, unsigned short& localPort)
	{
		if (!this->setLocalAddress(error, localHost, localPort))
		{
			return false;
		}
		if (!this->tryCreateSocket(error))
		{
			return false;
		}
		// bind to host:port
		if (!this->_checkResult(error, ::bind(this->sock, this->localInfo->ai_addr, (int)this->localInfo->ai_addrlen), "bind()"))
		{
			return false;
		}
		if (localPort == 0)
		{
			this->_getLocalHostPort(localHost, localPort);
		}
		return true;
	}

	void PlatformSocket::_getLocalHostPort(Host& host, unsigned short& port) const
	{
		sockaddr_in address;
		socklen_t addressSize = (socklen_t)sizeof(sockaddr_in);
		memset(&address, 0, addressSize);
		address.sin_family = AF_INET;
		address.sin_addr.s_addr = IN_ADDRT_T_TYPECAST __inet_addr(host.toString().cStr());
		address.sin_port = __htons(port);
		std::unique_lock lock(mutexGetsockname);
		getsockname(this->sock, (sockaddr*)&address, &addressSize);
		lock.unlock();
		host = Host(__inet_ntoa(address.sin_addr));
		port = __ntohs(address.sin_port);
	}

	bool PlatformSocket::joinMulticastGroup(hstr& error, Host interfaceHost, Host groupAddress)
	{
		ip_mreq group;
		group.imr_interface.s_addr = IN_ADDRT_T_TYPECAST __inet_addr(interfaceHost.toString().cStr());
		group.imr_multiaddr.s_addr = IN_ADDRT_T_TYPECAST __inet_addr(groupAddress.toString().cStr());
		return this->_checkResult(error, setsockopt(this->sock, IPPROTO_IP, IP_ADD_MEMBERSHIP, (char*)&group, sizeof(ip_mreq)), "setsockopt()");
	}

	bool PlatformSocket::leaveMulticastGroup(hstr& error, Host interfaceHost, Host groupAddress)
	{
		ip_mreq group;
		group.imr_interface.s_addr = IN_ADDRT_T_TYPECAST __inet_addr(interfaceHost.toString().cStr());
		group.imr_multiaddr.s_addr = IN_ADDRT_T_TYPECAST __inet_addr(groupAddress.toString().cStr());
		return this->_checkResult(error, setsockopt(this->sock, IPPROTO_IP, IP_DROP_MEMBERSHIP, (char*)&group, sizeof(ip_mreq)), "setsockopt()");
	}

	bool PlatformSocket::setNagleAlgorithmActive(hstr& error, bool value)
	{
		int noDelay = (value ? 0 : 1);
		return this->_checkResult(error, setsockopt(this->sock, IPPROTO_TCP, TCP_NODELAY, (char*)&noDelay, sizeof(int)), "setsockopt()");
	}

	bool PlatformSocket::setMulticastInterface(hstr& error, Host interfaceHost)
	{
		in_addr local;
		local.s_addr = IN_ADDRT_T_TYPECAST __inet_addr(interfaceHost.toString().cStr());
		return this->_checkResult(error, setsockopt(this->sock, IPPROTO_IP, IP_MULTICAST_IF, (char*)&local, sizeof(in_addr)), "setsockopt()");
	}

	bool PlatformSocket::setMulticastTtl(hstr& error, int value)
	{
		return this->_checkResult(error, setsockopt(this->sock, IPPROTO_IP, IP_MULTICAST_TTL, (char*)&value, sizeof(int)), "setsockopt()");
	}

	bool PlatformSocket::setMulticastLoopback(hstr& error, bool value)
	{
		int loopBack = (value ? 1 : 0);
		return this->_checkResult(error, setsockopt(this->sock, IPPROTO_IP, IP_MULTICAST_LOOP, (char*)&loopBack, sizeof(int)), "setsockopt()");
	}

	bool PlatformSocket::disconnect()
	{
		{
			std::scoped_lock lock(mutexFreeaddrinfo);
			if (this->localInfo != nullptr)
			{
				freeaddrinfo(this->localInfo);
				this->localInfo = nullptr;
			}
			if (this->remoteInfo != nullptr)
			{
				freeaddrinfo(this->remoteInfo);
				this->remoteInfo = nullptr;
			}
		}
		if (this->address != nullptr)
		{
			free(this->address);
			this->address = nullptr;
		}
		if (this->sock != NO_SOCKET)
		{
			closesocket(this->sock);
			this->sock = NO_SOCKET;
		}
		bool previouslyConnected = this->connected;
		this->connected = false;
		return previouslyConnected;
	}

	bool PlatformSocket::send(hstr& error, hstream* stream, int& count, int& sent)
	{
		const char* data = (const char*)&(*stream)[(int)stream->position()];
		int size = hlimitUpper((int)(stream->size() - stream->position()), count);
		int result = 0;
		if (!this->connectionLess)
		{
			result = (int)::send(this->sock, data, size, 0);
		}
		else if (this->remoteInfo != nullptr)
		{
			result = (int)::sendto(this->sock, data, size, 0, this->remoteInfo->ai_addr, (int)this->remoteInfo->ai_addrlen);
		}
		else if (this->address != nullptr)
		{
			result = (int)::sendto(this->sock, data, size, 0, (sockaddr*)this->address, sizeof(*this->address));
		}
		else
		{
			hlog::warn(logTag, "Trying to send without a remote host!");
		}
		this->_checkResult(error, 0, "sendto()");
		if (result >= 0)
		{
			stream->seek(result);
			sent += result;
			count -= result;
			return true;
		}
		return false;
	}

	bool PlatformSocket::receive(hstr& error, hstream* stream, int& maxCount, std::mutex* mutex)
	{
		unsigned long receivedCount = 0;
		if (!this->_checkReceivedCount(error, &receivedCount))
		{
			return false;
		}
		if (receivedCount == 0)
		{
			return true;
		}
		int readCount = hlimitUpper((int)receivedCount, this->bufferSize);
		if (maxCount > 0) // if don't read everything
		{
			readCount = hlimitUpper(readCount, maxCount);
		}
		readCount = (int)recv(this->sock, this->receiveBuffer, readCount, 0);
		if (!this->_checkResult(error, readCount, "recv()", false))
		{
			return false;
		}
		if (mutex != nullptr)
		{
			std::scoped_lock lock(*mutex);
			stream->writeRaw(this->receiveBuffer, readCount);
		}
		else
		{
			stream->writeRaw(this->receiveBuffer, readCount);
		}
		if (maxCount > 0) // if not trying to read everything at once
		{
			maxCount -= readCount;
		}
		return true;
	}

	bool PlatformSocket::receiveFrom(hstr& error, hstream* stream, Host& remoteHost, unsigned short& remotePort)
	{
		unsigned long receivedCount = 0;
		if (!this->_checkReceivedCount(error, &receivedCount))
		{
			return false;
		}
		if (receivedCount == 0)
		{
			return true;
		}
		int read = hlimitUpper((int)receivedCount, this->bufferSize);
		sockaddr_storage address;
		socklen_t size = (socklen_t)sizeof(sockaddr_storage);
		this->_setNonBlocking(true);
		read = (int)recvfrom(this->sock, this->receiveBuffer, read, 0, (sockaddr*)&address, &size);
		bool check = this->_checkResult(error, read, "recvfrom()");
		this->_setNonBlocking(false);
		if (!check)
		{
			return false;
		}
		if (read > 0)
		{
			stream->writeRaw(this->receiveBuffer, read);
			// get the IP and port of the connected client
			char hostString[NI_MAXHOST] = {'\0'};
			char portString[NI_MAXSERV] = {'\0'};
			{
				std::scoped_lock lock(mutexGetnameinfo);
				getnameinfo((sockaddr*)&address, size, hostString, NI_MAXHOST, portString, NI_MAXSERV, NI_NUMERICHOST | NI_NUMERICSERV);
			}
			remoteHost = Host(hostString);
			remotePort = (unsigned short)(int)hstr(portString);
		}
		return true;
	}

	bool PlatformSocket::_checkReceivedCount(hstr& error, unsigned long* receivedCount)
	{
#ifndef _WIN32 // Unix requires a select() call before using ioctl/ioctlsocket
		timeval interval = {0, 1};
		fd_set readSet;
		FD_ZERO(&readSet);
		FD_SET(this->sock, &readSet);
		int result = select(this->sock + 1, &readSet, nullptr, nullptr, &interval);
		if (!this->_checkResult(error, result, "select()"))
		{
			return false;
		}
		if (result == 0)
		{
			return true;
		}
#endif
		// control socket IO
		return this->_checkResult(error, ioctlsocket(this->sock, FIONREAD, (unsigned long*)receivedCount), "ioctlsocket()", false);
	}

	bool PlatformSocket::listen(hstr& error)
	{
		return this->_checkResult(error, ::listen(this->sock, SOMAXCONN), "listen()", false);
	}

	bool PlatformSocket::accept(hstr& error, Socket* socket)
	{
		PlatformSocket* other = socket->socket;
		socklen_t size = (socklen_t)sizeof(sockaddr_storage);
		other->address = (sockaddr_storage*)malloc(size);
		this->_setNonBlocking(true);
		other->sock = (unsigned int)::accept(this->sock, (sockaddr*)other->address, &size);
		bool check = other->_checkResult(error, other->sock, "accept()");
		this->_setNonBlocking(false);
		if (!check)
		{
			return false;
		}
		// get the IP and port of the connected client
		char hostString[NI_MAXHOST] = {'\0'};
		char portString[NI_MAXSERV] = {'\0'};
		{
			std::scoped_lock lock(mutexGetnameinfo);
			getnameinfo((sockaddr*)other->address, size, hostString, NI_MAXHOST, portString, NI_MAXSERV, NI_NUMERICHOST | NI_NUMERICSERV);
		}
		Host localHost;
		unsigned short localPort = 0;
		this->_getLocalHostPort(localHost, localPort);
		((SocketBase*)socket)->_activateConnection(Host(hostString), (unsigned short)(int)hstr(portString), localHost, localPort);
		other->connected = true;
		return true;
	}

	bool PlatformSocket::_checkResult(hstr& error, int result, chstr functionName, bool disconnectOnError)
	{
		if (result < 0)
		{
			PlatformSocket::_printLastError(error, functionName);
			if (disconnectOnError)
			{
				this->disconnect();
			}
			return false;
		}
		return true;
	}

	bool PlatformSocket::broadcast(hstr& error, const harray<NetworkAdapter>& adapters, unsigned short port, hstream* stream, int count)
	{
		const char* data = (const char*)&(*stream)[(int)stream->position()];
		int size = hlimitUpper((int)(stream->size() - stream->position()), count);
		int broadcast = 1;
		if (!this->_checkResult(error, setsockopt(this->sock, SOL_SOCKET, SO_BROADCAST, (const char*)&broadcast, sizeof(broadcast)), "setsockopt", false))
		{
			return false;
		}
		sockaddr_in address;
		memset(&address, 0, sizeof(sockaddr_in));
		address.sin_family = FAMILY_CONNECT_INET;
		address.sin_port = __htons(port);
		int maxResult = 0;
		socklen_t addrSize = sizeof(sockaddr_in);
		Host broadcastIp;
		harray<Host> ips = adapters.mapped<Host>([](const NetworkAdapter& adapter) { return adapter.getBroadcastIp(); });
		ips.removeDuplicates(); // to avoid broadcasting on the same IP twice, just to be sure
		for (const Host& ip : ips)
		{
			address.sin_addr.s_addr = IN_ADDRT_T_TYPECAST __inet_addr(ip.toString().cStr());
			int result = (int)sendto(this->sock, data, size, 0, (sockaddr*)&address, addrSize);
			if (this->_checkResult(error, result, "sendto()", false) && result > 0)
			{
				maxResult = std::max(result, maxResult);
			}
		}
		broadcast = 0;
		// this one must not fail or the socket will be in an unconsistent state
		if (!this->_checkResult(error, setsockopt(this->sock, SOL_SOCKET, SO_BROADCAST, (const char*)&broadcast, sizeof(broadcast)), "setsockopt"))
		{
			return false;
		}
		if (maxResult > 0)
		{
			stream->seek(maxResult);
			return true;
		}
		return false;
	}

	Host PlatformSocket::resolveHost(hstr& error, Host domain)
	{
		addrinfo hints;
		addrinfo* info;
		memset(&hints, 0, sizeof(hints));
		hints.ai_family = FAMILY_CONNECT_INET;
		{
			std::scoped_lock getaddrinfoLock(mutexGetaddrinfo);
			int result = getaddrinfo(domain.toString().cStr(), nullptr, &hints, &info);
			if (result != 0)
			{
				error = __gai_strerror(result) + " (No Internet connection?)";
				hlog::error(logTag, error);
				return Host();
			}
		}
		in_addr address;
		address.s_addr = ((sockaddr_in*)(info->ai_addr))->sin_addr.s_addr;
		{
			std::scoped_lock freeaddrinfoLock(mutexFreeaddrinfo);
			freeaddrinfo(info);
		}
		return Host(__inet_ntoa(address));
	}

	Host PlatformSocket::resolveIp(hstr& error, Host ip)
	{
		sockaddr_in address;
		address.sin_family = FAMILY_CONNECT_INET;
		inet_pton(address.sin_family, ip.toString().cStr(), &address.sin_addr);
		char hostName[NI_MAXHOST] = {'\0'};
		std::scoped_lock lock(mutexGetnameinfo);
		int result = getnameinfo((sockaddr*)&address, sizeof(address), hostName, sizeof(hostName), nullptr, 0, NI_NUMERICHOST);
		if (result != 0)
		{
			error = __gai_strerror(result) + " (No Internet connection?)";
			hlog::error(logTag, error);
			return Host();
		}
		return Host(hostName);
	}

	unsigned short PlatformSocket::resolveServiceName(hstr& error, chstr serviceName)
	{
		addrinfo hints;
		addrinfo* info;
		memset(&hints, 0, sizeof(hints));
		hints.ai_family = FAMILY_CONNECT_INET;
		{
			std::scoped_lock getaddrinfoLock(mutexGetaddrinfo);
			int result = getaddrinfo(nullptr, serviceName.cStr(), &hints, &info);
			if (result != 0)
			{
				error = __gai_strerror(result) + " (No Internet connection?)";
				hlog::error(logTag, error);
				return 0;
			}
		}
		unsigned short port = ((sockaddr_in*)(info->ai_addr))->sin_port;
		std::scoped_lock freeaddrinfoLock(mutexFreeaddrinfo);
		freeaddrinfo(info);
		return port;
	}

	harray<NetworkAdapter> PlatformSocket::getNetworkAdapters(hstr& error)
	{
		harray<NetworkAdapter> result;
#ifdef _WIN32
		PIP_ADAPTER_INFO info = nullptr;
		unsigned long size = sizeof(IP_ADAPTER_INFO);
		info = (IP_ADAPTER_INFO*)malloc(sizeof(IP_ADAPTER_INFO));
		if (info == nullptr)
		{
			error = "Not enough memory!";
			hlog::error(logTag, error);
			return result;
		}
		if (GetAdaptersInfo(info, &size) == ERROR_BUFFER_OVERFLOW) // gets the size required if necessary
		{
			free(info);
			info = (IP_ADAPTER_INFO*)malloc(size);
			if (info == nullptr)
			{
				error = "Not enough memory!";
				hlog::error(logTag, error);
				return result;
			}
		}
		if ((GetAdaptersInfo(info, &size)) != NO_ERROR)
		{
			error = "Not enough memory!";
			hlog::error(logTag, error);
			return result;
		}
		PIP_ADAPTER_INFO pAdapter = info;
		while (pAdapter != nullptr)
		{
			int comboIndex = pAdapter->ComboIndex;
			int index = pAdapter->Index;
			hstr name = pAdapter->AdapterName;
			hstr description = pAdapter->Description;
			hstr type;
			switch (pAdapter->Type)
			{
			case MIB_IF_TYPE_ETHERNET:	type = "Ethernet";								break;
			case MIB_IF_TYPE_TOKENRING:	type = "Token Ring";							break;
			case MIB_IF_TYPE_FDDI:		type = "FDDI";									break;
			case MIB_IF_TYPE_PPP:		type = "PPP";									break;
			case MIB_IF_TYPE_LOOPBACK:	type = "Lookback";								break;
			case MIB_IF_TYPE_SLIP:		type = "Slip";									break;
			case MIB_IF_TYPE_OTHER:		type = "Other";									break;
			default:					type = "Unknown type " + hstr(pAdapter->Type);	break;
			}
			Host address(pAdapter->IpAddressList.IpAddress.String);
			Host mask(pAdapter->IpAddressList.IpMask.String);
			Host gateway("0.0.0.0");
			result += NetworkAdapter(comboIndex, index, name, description, type, address, mask, gateway);
			pAdapter = pAdapter->Next;
		}
#else
		struct ifaddrs* ifaddr = nullptr;
		if (getifaddrs(&ifaddr) != -1)
		{
			struct ifaddrs* ifa = nullptr;
			for (ifa = ifaddr; ifa != nullptr; ifa = ifa->ifa_next)
			{
				if (ifa->ifa_addr != nullptr)
				{
					int family = ifa->ifa_addr->sa_family;
					if (family == AF_INET)// || family == AF_INET6) // sakit only supports IPV4 for now
					{
						Host host = __inet_ntoa(((sockaddr_in*)ifa->ifa_addr)->sin_addr);
						Host mask = __inet_ntoa(((sockaddr_in*)ifa->ifa_netmask)->sin_addr);
						Host gateway;
						if (ifa->ifa_dstaddr != nullptr)
						{
							gateway = __inet_ntoa(((sockaddr_in*)ifa->ifa_dstaddr)->sin_addr);
						}
						else // when it's localhost, gateway can be nullptr
						{
							gateway = Host::Any;
						}
						hstr name = ifa->ifa_name;
						hstr description = name + " network adapter";
						result += NetworkAdapter(0, 0, name, description, "", host, mask, "");
					}
				}
			}
			freeifaddrs(ifaddr);
		}
#endif
		return result;
	}

}
