/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include "sakit/Host.h"
#include "sakit/NetworkAdapter.h"

namespace sakit
{
	NetworkAdapter::NetworkAdapter(int comboIndex, int index, chstr name, chstr description, chstr type,
		const Host& address, const Host& mask, const Host& gateway) :
		comboIndex(comboIndex),
		index(index),
		name(name),
		description(description),
		type(type),
		address(address),
		mask(mask),
		gateway(gateway)
	{
	}

	Host NetworkAdapter::getBroadcastIp() const
	{
		if (!this->address.isIp())
		{
			return Host("255.255.255.255");
		}
		if (!this->mask.isIp())
		{
			return Host("255.255.255.255");
		}
		harray<int> numerics = this->address.toString().split('.').cast<int>();
		harray<int> maskNumerics = this->mask.toString().split('.').cast<int>();
		for_iter (i, 0, 4)
		{
			numerics[i] = ((numerics[i] & maskNumerics[i]) | (~maskNumerics[i])) & 0xFF;
		}
		return Host((unsigned char)numerics[0], (unsigned char)numerics[1], (unsigned char)numerics[2], (unsigned char)numerics[3]);
	}
	
}
