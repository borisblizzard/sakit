/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/harray.h>
#include <hltypes/hlog.h>
#include <hltypes/hstring.h>

#include "sakit/Host.h"
#include "sakit/sakit.h"

#include "platform/PlatformSocket.h"

namespace sakit
{
	const Host Host::Localhost("localhost");
	const Host Host::Any("0.0.0.0");

	Host::Host()
	{
	}

	Host::Host(chstr domain) :
		address(domain)
	{
	}

	Host::Host(const char* domain) :
		Host(hstr(domain))
	{
	}

	Host::Host(unsigned char a, unsigned char b, unsigned char c, unsigned char d) :
		address(hsprintf("%d.%d.%d.%d", a, b, c, d))
	{
	}

	bool Host::isIp() const
	{
		harray<hstr> fragments = this->address.split('.');
		if (fragments.size() != 4)
		{
			return false;
		}
		return fragments.matchesAll([](chstr value) { return (value.isNumber() && (int)value < 256); });
	}

	hstr Host::toString() const
	{
		return this->address;
	}

	bool Host::operator==(const Host& other) const
	{
		return (this->address == other.address);
	}

	bool Host::operator!=(const Host& other) const
	{
		return (this->address != other.address);
	}

	bool Host::operator<(const Host& other) const
	{
		return (strcmp(this->address.cStr(), other.address.cStr()) < 0);
	}

	bool Host::operator<=(const Host& other) const
	{
		return (*this == other || *this < other);
	}

	bool Host::operator>(const Host& other) const
	{
		return !(*this <= other);
	}

	bool Host::operator>=(const Host& other) const
	{
		return (*this == other || *this > other);
	}

}
