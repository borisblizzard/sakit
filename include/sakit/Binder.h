/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_BINDER_H
#define SAKIT_BINDER_H

#include <mutex>

#include "sakit/sakitExport.h"
#include "sakit/State.h"

namespace sakit
{
	class BinderDelegate;
	class BinderThread;
	class Host;
	class PlatformSocket;

	class sakitExport Binder
	{
	public:
		virtual ~Binder();

		bool isBinding();
		bool isBound();
		bool isUnbinding();

		bool bind(Host localHost, unsigned short localPort = 0);
		bool bind(unsigned short localPort = 0);
		bool unbind();

		bool bindAsync(Host localHost, unsigned short localPort = 0);
		bool bindAsync(unsigned short localPort = 0);
		bool unbindAsync();

	protected:
		Binder(PlatformSocket* socket, BinderDelegate* binderDelegate);

		virtual hstr& _getLastError() = 0;

		void _integrate(State* stateValue, std::mutex* mutexStateValue, Host* localHost, unsigned short* localPort);
		void _update(float timeDelta = 0.0f);

		bool _canBind(State state) const;
		bool _canUnbind(State state) const;

	private:
		Binder(const Binder& other) = delete;

		PlatformSocket* _socket = nullptr;
		State* _state = nullptr;
		std::mutex* _mutexState = nullptr;
		Host* _localHost = nullptr;
		unsigned short* _localPort = nullptr;
		BinderThread* _thread = nullptr;
		BinderDelegate* _binderDelegate = nullptr;

	};

}
#endif
