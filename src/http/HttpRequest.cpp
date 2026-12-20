/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include <hltypes/hurl.h>

#include "sakit/HttpRequest.h"
#include "sakit/sakit.h"

#include "platform/PlatformHttp.h"

namespace sakit
{
	HttpRequest::HttpRequest(const Method& method, const hurl& url) :
		method(method),
		url(url),
		timeout(sakit::getGlobalTimeout())
	{
	}

	HttpRequest::~HttpRequest()
	{
	}

	int64_t HttpRequest::run()
	{
		return PlatformHttp::run(this);
	}

	bool HttpRequest::cancel(int64_t id)
	{
		return PlatformHttp::cancel(id);
	}

}
