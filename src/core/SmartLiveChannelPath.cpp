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


#include "SmartLiveChannelPath.h"

LiveChannelPath SmartLiveChannelPath::path( const Facts& facts, const Timing& timing, qint64 now_msecs ) noexcept
{
  if( !facts.hasMaterial )
    return LiveChannelPath::None;
  if( timing.forceTcp )
    return facts.directLink ? LiveChannelPath::Tcp : LiveChannelPath::None;
  if( hearing( facts, timing, now_msecs ) && within( facts.peerHearsUsAtMsecs, timing.probeMsecs, now_msecs ) )
    return LiveChannelPath::Udp;
  if( within( facts.openedAtMsecs, timing.probeMsecs - 1, now_msecs ) )
    return LiveChannelPath::Probing;
  return facts.directLink ? LiveChannelPath::Tcp : LiveChannelPath::None;
}

SmartLiveChannelPath::ProbeTarget SmartLiveChannelPath::probeTarget( const Facts& facts, const Timing& timing, qint64 now_msecs ) noexcept
{
  if( !facts.hasMaterial || timing.forceTcp )
    return ProbeTarget::None;
  switch( path( facts, timing, now_msecs ) )
  {
  case LiveChannelPath::Probing:
    return due( facts.lastProbeAtMsecs, timing.probeIntervalMsecs, now_msecs ) ? ProbeTarget::AllEndpoints : ProbeTarget::None;
  case LiveChannelPath::Udp:
    return due( facts.lastProbeAtMsecs, timing.keepaliveMsecs, now_msecs ) ? ProbeTarget::LearnedAddress : ProbeTarget::None;
  case LiveChannelPath::Tcp:
  case LiveChannelPath::None:
    if( due( facts.lastSprayAtMsecs, timing.reprobeMsecs, now_msecs ) )
      return ProbeTarget::AllEndpoints;
    if( facts.hasLearnedAddress && due( facts.lastProbeAtMsecs, timing.keepaliveMsecs, now_msecs ) )
      return ProbeTarget::LearnedAddress;
    return ProbeTarget::None;
  case LiveChannelPath::NumLiveChannelPaths:
    break;
  }
  return ProbeTarget::None;
}

bool SmartLiveChannelPath::hearing( const Facts& facts, const Timing& timing, qint64 now_msecs ) noexcept
{
  return within( facts.heardAtMsecs, timing.probeMsecs, now_msecs );
}
