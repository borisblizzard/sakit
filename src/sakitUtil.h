/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_UTIL_H
#define SAKIT_UTIL_H

#include <mutex>

#include <hltypes/harray.h>
#include <hltypes/hlog.h>
#include <hltypes/hstring.h>

#include "sakit/sakit.h"
#include "sakit/State.h"

namespace sakit
{
	class Base;

	extern int bufferSize;
	extern harray<Base*> connections;
	extern std::mutex connectionsMutex;
	extern std::mutex updateMutex;

	/// @param[out] message Why the state does not allow the action, the text that is logged.
	inline bool _checkState(const State& current, const harray<State>& allowed, chstr action, bool silent = false, hstr* message = nullptr)
	{
		if (!sakit::isInitialized())
		{
			hstr text = "SAKit is not initialized!";
			hlog::error(logTag, text);
			if (message != nullptr)
			{
				*message = text;
			}
			return false;
		}
		if (allowed.has(current))
		{
			return true;
		}
		hstr text = "Cannot " + action + ", current state is: " + current.getName();
		if (!silent)
		{
			hlog::warn(logTag, text);
		}
		if (message != nullptr)
		{
			*message = text;
		}
		return false;
	}

}
#endif
