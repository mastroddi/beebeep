//////////////////////////////////////////////////////////////////////
//
// BeeBEEP
//
// Peer-to-peer (P2P) secure messenger for mobile and desktop platforms.
//
// Copyright (C) 2010-2026 Marco Mastroddi
// SPDX-License-Identifier: GPL-3.0-only
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License version 3 as
// published by the Free Software Foundation.
//
// This program is distributed in the hope that it will be useful, but
// WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the GNU
// General Public License for more details. You should have received a
// copy of it along with this program (LICENSE); if not, see
// <https://www.gnu.org/licenses/>.
//
// Author: Marco Mastroddi <https://www.marcomastroddi.com>
//
//////////////////////////////////////////////////////////////////////

#include "SmartCallTalkMode.h"

SmartCallTalkMode::Way SmartCallTalkMode::decide( PluginParticipantPath::Kind kind, LiveChannelPath channel, bool far_end_hello, bool push_to_talk_chosen ) noexcept
{
  if( kind == PluginParticipantPath::Kind::None || kind == PluginParticipantPath::Kind::NumKinds )
    return Way::None;
  // The live channel reaches the far end (UDP, the TCP fallback, or probing over TCP): both at once, whatever else links them.
  if( channel == LiveChannelPath::Probing || channel == LiveChannelPath::Udp || channel == LiveChannelPath::Tcp )
    return push_to_talk_chosen ? Way::PushToTalkLive : Way::Duplex;
  // No live channel: one Bluetooth hop carries one voice at a time; a relay carries none.
  if( kind == PluginParticipantPath::Kind::Bluetooth && far_end_hello )
    return Way::PushToTalkData;
  return Way::None;
}

SmartCallTalkMode::Notice SmartCallTalkMode::notice( Way before, Way after ) noexcept
{
  if( after == Way::PushToTalkData && ( before == Way::Duplex || before == Way::PushToTalkLive ) )
    return Notice::WeakPath;
  if( before == Way::PushToTalkData && after == Way::Duplex )
    return Notice::PathBack;
  return Notice::None;
}

bool SmartCallTalkMode::isPushToTalk( Way way ) noexcept
{
  return way == Way::PushToTalkLive || way == Way::PushToTalkData;
}
