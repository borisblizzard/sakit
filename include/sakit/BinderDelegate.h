/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_BINDER_DELEGATE_H
#define SAKIT_BINDER_DELEGATE_H

#include "sakit/Host.h"
#include "sakit/sakitExport.h"

namespace sakit
{
	class Binder;

	class sakitExport BinderDelegate
	{
	public:
		BinderDelegate();
		virtual ~BinderDelegate();

		virtual void onBound(Binder* binder, const Host& localHost, unsigned short localPort);
		virtual void onBindFailed(Binder* binder, const Host& localHost, unsigned short localPort);
		virtual void onUnbound(Binder* binder, const Host& localHost, unsigned short localPort);
		virtual void onUnbindFailed(Binder* binder, const Host& localHost, unsigned short localPort);

	};

}
#endif
