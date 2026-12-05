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


#include "SmartIdentityJudge.h"

SmartIdentityJudge::Verdict SmartIdentityJudge::judge( const Facts& facts ) noexcept
{
  // **A first key for a 5.x user is the person's to confirm**: their uuid
  // is derived from an account and a domain anyone can type, so the first
  // native client to present it may be anyone -- the setting never decides.
  if( facts.pinnedKey.isEmpty() )
    return facts.knownAsLegacyUser ? Verdict::FirstPinToConfirm : Verdict::FirstPin;

  if( facts.provenKey == facts.pinnedKey )
    return Verdict::Proven;

  if( facts.pinnedIsVerified && !facts.overBluetooth )
    return Verdict::Rejected;

  if( facts.pinnedKeyProvenByLiveLink )
    return Verdict::Mismatch;

  // **A radio proves a key was near, not whose**: another key over
  // Bluetooth always waits for the person, whatever the setting.
  if( facts.overBluetooth )
    return Verdict::Mismatch;

  return facts.autoAcceptKeyChanges ? Verdict::ChangedAccepted : Verdict::Mismatch;
}

SmartIdentityJudge::CardVerdict SmartIdentityJudge::judgeCard( const CardFacts& facts ) noexcept
{
  if( !facts.cardKeysArePair )
    return CardVerdict::Discarded;

  if( facts.pinnedE2EKey.isEmpty() )
    return CardVerdict::Introduce;

  if( facts.cardE2EKey != facts.pinnedE2EKey )
    return facts.pinnedOnGossipAlone && !facts.pinnedIsVerified ? CardVerdict::ReportsKey : CardVerdict::Discarded;

  if( facts.pinnedSigningKey.isEmpty() )
    return CardVerdict::AddsSigningKey;

  return facts.cardSigningKey == facts.pinnedSigningKey ? CardVerdict::Consistent : CardVerdict::Discarded;
}

bool SmartIdentityJudge::isDifferentKey( Verdict verdict ) noexcept
{
  return verdict == Verdict::Rejected || verdict == Verdict::ChangedAccepted || verdict == Verdict::Mismatch;
}

QString SmartIdentityJudge::verdictName( Verdict verdict )
{
  switch( verdict )
  {
  case Verdict::FirstPin:        return QStringLiteral( "FirstPin" );
  case Verdict::Proven:          return QStringLiteral( "Proven" );
  case Verdict::Rejected:        return QStringLiteral( "Rejected" );
  case Verdict::ChangedAccepted: return QStringLiteral( "ChangedAccepted" );
  case Verdict::Mismatch:        return QStringLiteral( "Mismatch" );
  case Verdict::FirstPinToConfirm: return QStringLiteral( "FirstPinToConfirm" );
  }
  return QString();
}
