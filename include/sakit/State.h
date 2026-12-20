/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#ifndef SAKIT_STATE_H
#define SAKIT_STATE_H

#include <hltypes/henum.h>

#include "sakit/sakitExport.h"

namespace sakit
{
	HL_ENUM_CLASS_PREFIX_DECLARE(sakitExport, State,
	(
		Idle,
		Binding,
		Bound,
		Unbinding,
		Connecting,
		Connected,
		Disconnecting,
		Running,
		Sending,
		Receiving,
		SendingReceiving,
		Finished,
		Failed
	),
		static harray<State> allowedBindStates;
		static harray<State> allowedUnbindStates;
		static harray<State> allowedConnectStates;
		static harray<State> allowedDisconnectStates;
		static harray<State> allowedSendStatesBasic;
		static harray<State> allowedReceiveStatesBasic;
		static harray<State> allowedStopReceiveStates;
		static harray<State> allowedSetDestinationStates;
		static harray<State> allowedJoinMulticastGroupStates;
		static harray<State> allowedLeaveMulticastGroupStates;
		static harray<State> allowedServerStartStates;
		static harray<State> allowedServerStopStates;
	);

}
#endif
