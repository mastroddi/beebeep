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

#include "SmartUpdateTrust.h"

#include "SmartUpdateNotice.h"

SmartUpdateTrust::Verdict SmartUpdateTrust::judge( UpdateFileSigner signer, const ReleaseFile& file, const UpdateTrust& kept )
{
  Verdict verdict;
  verdict.next = kept;

  const bool offline = signer == UpdateFileSigner::Offline || signer == UpdateFileSigner::Both;
  const bool online = ( signer == UpdateFileSigner::Online || signer == UpdateFileSigner::Both ) && !kept.onlineKeyRevoked;
  if( !offline && !online )
  {
    verdict.why = signer == UpdateFileSigner::None ? QStringLiteral( "no signature verifies" )
                                                   : QStringLiteral( "signed only by the online key, which an offline-signed file revoked" );
    return verdict;
  }

  // A stolen build-machine key must not send every 6.0 to a page of the thief's.
  if( !offline && !file.pageOnSite() )
  {
    verdict.why = QStringLiteral( "a page off beebeep.net signed by the online key alone" );
    return verdict;
  }

  const bool resets = offline && file.floorReset() > kept.floorReset;
  if( !resets && !SmartUpdateNotice::acceptsSerial( file.serial(), kept.floor ) )
  {
    verdict.why = QStringLiteral( "the file's serial %1 is older than %2: an older file replayed" ).arg( file.serial() ).arg( kept.floor );
    return verdict;
  }

  verdict.accepted = true;
  verdict.next.floor = file.serial();
  if( resets )
  {
    verdict.next.floorReset = file.floorReset();
    verdict.why = QStringLiteral( "floor reset %1 obeyed: the floor is now %2" ).arg( file.floorReset() ).arg( file.serial() );
  }
  if( offline && file.onlineKeyRevoked() && !kept.onlineKeyRevoked )
  {
    verdict.next.onlineKeyRevoked = true;
    verdict.why += ( verdict.why.isEmpty() ? QString() : QStringLiteral( "; " ) ) + QStringLiteral( "the online key is no longer trusted for the update file" );
  }
  return verdict;
}
