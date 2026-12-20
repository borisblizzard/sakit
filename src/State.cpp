/// @file
/// 
/// @copyright This program is free software; you can redistribute it and/or modify it under
/// the terms of the BSD license: http://opensource.org/licenses/BSD-3-Clause

#include "sakit/State.h"

namespace sakit
{
	harray<State> _State::allowedBindStates = { State::Idle };
	harray<State> _State::allowedUnbindStates = { State::Bound };
	harray<State> _State::allowedConnectStates = { State::Idle };
	harray<State> _State::allowedDisconnectStates = { State::Connected };
	harray<State> _State::allowedSendStatesBasic = { State::Receiving };
	harray<State> _State::allowedReceiveStatesBasic = { State::Sending };
	harray<State> _State::allowedStopReceiveStates = { State::Receiving, State::SendingReceiving };
	harray<State> _State::allowedSetDestinationStates = { State::Bound };
	harray<State> _State::allowedJoinMulticastGroupStates = { State::Bound, State::Sending, State::Receiving, State::SendingReceiving };
	harray<State> _State::allowedLeaveMulticastGroupStates = { State::Bound, State::Sending, State::Receiving, State::SendingReceiving };
	harray<State> _State::allowedServerStartStates = { State::Bound };
	harray<State> _State::allowedServerStopStates = { State::Running };
}
