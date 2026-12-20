/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_HOST_H
#define SAKIT_HOST_H

#include <hltypes/harray.h>
#include <hltypes/hltypesUtil.h>
#include <hltypes/hstring.h>

#include "sakit/sakitExport.h"

namespace sakit
{
	class sakitExport Host
	{
	public:
		Host();
		Host(chstr domain);
		Host(const char* domain);
		Host(unsigned char a, unsigned char b, unsigned char c, unsigned char d);

		bool isIp() const;

		hstr toString() const;

		bool operator==(const Host& other) const;
		bool operator!=(const Host& other) const;
		bool operator<(const Host& other) const;
		bool operator<=(const Host& other) const;
		bool operator>(const Host& other) const;
		bool operator>=(const Host& other) const;

		static const Host Localhost;
		static const Host Any;

	protected:
		hstr address;

	};

}
#endif
