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


#include "SmartPluginInvitePolicy.h"

SmartPluginInvitePolicy::Verdict SmartPluginInvitePolicy::verdict( const PluginMode& mode, const Facts& facts ) noexcept
{
  if( !mode.offeredHere )
    return Verdict::NotOfferedHere; // this side's own build, before anything about the contact
  if( facts.isBlocked )
    return Verdict::Blocked;
  if( facts.keyChangeUnconfirmed )
    return Verdict::KeyChangeUnconfirmed; // before the relationship: the change itself suspends a Contact, and this is why
  if( !facts.isContact && !facts.becomesContact )
    return Verdict::ContactToVerify;
  if( facts.isLegacy )
  {
    // A 5.x has no plugins; a mode that rings is still told to it, as a line in its chat (the bridge words it). Online, it
    // reads it at once, so each attempt is one line; away, one waits at a time, as for anybody.
    if( !mode.rings )
      return Verdict::LegacyPeer;
    if( facts.localLiveSessionActive && isLiveMode( mode ) )
      return Verdict::InLiveSession;
    return facts.online || !facts.missedInvitationWaiting ? Verdict::SendAsMissed : Verdict::Offline;
  }
  if( facts.localLiveSessionActive && isLiveMode( mode ) )
    return Verdict::InLiveSession;
  if( !facts.hasPlugin && facts.capabilitiesKnown )
    return Verdict::NoCapability;
  if( !facts.online && isLiveMode( mode ) )
    return mode.rings && !facts.missedInvitationWaiting ? Verdict::SendAsMissed : Verdict::Offline;
  if( !pathIsStrongEnough( mode, facts.pathKind ) )
    return Verdict::PathTooWeak;
  if( facts.maxPendingInvitesPerPlugin > 0 && facts.pendingInvitesForPlugin >= facts.maxPendingInvitesPerPlugin )
    return Verdict::TooManyPending;
  return facts.hasPlugin ? Verdict::Invitable : Verdict::InvitableCapabilityUnknown;
}

bool SmartPluginInvitePolicy::isInvitable( Verdict verdict ) noexcept
{
  return verdict == Verdict::Invitable || verdict == Verdict::InvitableCapabilityUnknown;
}

bool SmartPluginInvitePolicy::isSentAsMissed( Verdict verdict ) noexcept
{
  return verdict == Verdict::SendAsMissed;
}

bool SmartPluginInvitePolicy::isLiveMode( const PluginMode& mode ) noexcept
{
  return mode.pace != PluginMode::Pace::Correspondence;
}

bool SmartPluginInvitePolicy::isSoloMode( const PluginMode& mode ) noexcept
{
  return mode.maxPlayers == 1;
}

bool SmartPluginInvitePolicy::pathIsStrongEnough( const PluginMode& mode, PluginParticipantPath::Kind path_kind ) noexcept
{
  switch( path_kind )
  {
  case PluginParticipantPath::Kind::None:
    return !isLiveMode( mode ); // offline now: a correspondence invite waits in the outbox, a live one was refused before this
  case PluginParticipantPath::Kind::Direct:
    return true;
  case PluginParticipantPath::Kind::Relay:
    return mode.requiredPath != PluginMode::PathClass::Direct && mode.relayAllowed;
  case PluginParticipantPath::Kind::Bluetooth:
    return mode.requiredPath == PluginMode::PathClass::Bluetooth;
  case PluginParticipantPath::Kind::NumKinds:
    break;
  }
  return false;
}

QString SmartPluginInvitePolicy::verdictName( Verdict verdict )
{
  switch( verdict )
  {
  case Verdict::Invitable: return QStringLiteral( "invitable" );
  case Verdict::InvitableCapabilityUnknown: return QStringLiteral( "capabilityUnknown" );
  case Verdict::NoCapability: return QStringLiteral( "noCapability" );
  case Verdict::ContactToVerify: return QStringLiteral( "contactToVerify" );
  case Verdict::Blocked: return QStringLiteral( "blocked" );
  case Verdict::InLiveSession: return QStringLiteral( "inLiveSession" );
  case Verdict::Offline: return QStringLiteral( "offline" );
  case Verdict::PathTooWeak: return QStringLiteral( "pathTooWeak" );
  case Verdict::TooManyPending: return QStringLiteral( "tooManyPending" );
  case Verdict::LegacyPeer: return QStringLiteral( "legacyPeer" );
  case Verdict::SendAsMissed: return QStringLiteral( "sendAsMissed" );
  case Verdict::NotOfferedHere: return QStringLiteral( "notOfferedHere" );
  case Verdict::KeyChangeUnconfirmed: return QStringLiteral( "keyChangeUnconfirmed" );
  case Verdict::NumVerdicts: break;
  }
  return QString();
}
