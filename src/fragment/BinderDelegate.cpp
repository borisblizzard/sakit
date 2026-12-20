/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include "sakit/BinderDelegate.h"

namespace sakit
{
	BinderDelegate::BinderDelegate()
	{
	}

	BinderDelegate::~BinderDelegate()
	{
	}

	void BinderDelegate::onBound(Binder* binder, const Host& localHost, unsigned short localPort)
	{
	}

	void BinderDelegate::onBindFailed(Binder* binder, const Host& localHost, unsigned short localPort)
	{
	}

	void BinderDelegate::onUnbound(Binder* binder, const Host& localHost, unsigned short localPort)
	{
	}

	void BinderDelegate::onUnbindFailed(Binder* binder, const Host& localHost, unsigned short localPort)
	{
	}

}
