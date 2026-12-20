/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_H
#define SAKIT_H

#include <hltypes/harray.h>
#include <hltypes/hstring.h>
#include <hltypes/hversion.h>

#include "sakit/Host.h"
#include "sakit/NetworkAdapter.h"
#include "sakit/sakitExport.h"

namespace sakit
{
	sakitExport extern const hstr logTag;
	sakitExport extern const hversion version;

	sakitFnExport void init(bool threadedUpdate = false);
	sakitFnExport bool isInitialized();
	sakitFnExport void destroy();
	sakitFnExport hstr getHostName();
	/// @brief A call to this function will trigger delegate callbacks and the callbacks of HTTP requests.
	sakitFnExport void update(float timeDelta = 0.0f);
	sakitFnExport int getBufferSize();
	sakitFnExport void setBufferSize(int value);
	sakitFnExport float getGlobalTimeout();
	sakitFnExport float getGlobalRetryFrequency();
	sakitFnExport void setGlobalTimeout(float globalTimeout);
	sakitFnExport void setGlobalTimeout(float globalTimeout, float globalRetryFrequency);
	sakitFnExport harray<NetworkAdapter> getNetworkAdapters(hstr& error);
	/// @return The IP of the domain/host.
	sakitFnExport Host resolveHost(hstr& error, Host domain);
	/// @return The domain/host associated with this IP address.
	sakitFnExport Host resolveIp(hstr& error, Host ip);
	/// @return The port for the given service name.
	sakitFnExport unsigned short resolveServiceName(hstr& error, chstr serviceName);
	/// @note Encodes e.g. " into &quot;
	sakitFnExport hstr encodeHtmlEntities(chstr string);
	/// @note Decodes e.g. &quot; into "
	sakitFnExport hstr decodeHtmlEntities(chstr string);

}
#endif
