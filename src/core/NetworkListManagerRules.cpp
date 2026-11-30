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

#include "NetworkListManagerRules.h"
#include "NetworkFingerprint.h"

namespace
{

/** True if created_stamp lies within hold_secs before now_stamp, both valid. */
bool isWithinHold( const QDateTime& created_stamp, const QDateTime& now_stamp, int hold_secs )
{
  if( hold_secs <= 0 || !created_stamp.isValid() || !now_stamp.isValid() )
    return false;

  const qint64 age_msecs = created_stamp.msecsTo( now_stamp );
  return age_msecs >= 0 && age_msecs < qint64( hold_secs ) * 1000;
}

}

bool NetworkListManagerRules::isBeingIdentified( const QDateTime& created_stamp, const QDateTime& local_now_stamp, const QDateTime& utc_now_stamp, int hold_secs )
{
  return isWithinHold( created_stamp, local_now_stamp, hold_secs ) || isWithinHold( created_stamp, utc_now_stamp, hold_secs );
}

bool NetworkListManagerRules::isHeld( const NetworkListManagerAnswer& answer, const QDateTime& local_now_stamp, const QDateTime& utc_now_stamp, int hold_secs )
{
  return !answer.networkId.isNull() && isBeingIdentified( answer.createdStamp, local_now_stamp, utc_now_stamp, hold_secs );
}

JoinedNetwork NetworkListManagerRules::withSystemNetwork( const JoinedNetwork& fallback, const NetworkListManagerAnswer& answer, const QDateTime& local_now_stamp,
                                                          const QDateTime& utc_now_stamp, int hold_secs )
{
  JoinedNetwork network = fallback;
  if( answer.networkId.isNull() )
    return network;

  if( isHeld( answer, local_now_stamp, utc_now_stamp, hold_secs ) )
  {
    network.networkId.clear();
    network.systemCategory = NetworkCategory::Unclassified;
    return network;
  }

  network.networkId = NetworkFingerprint::fromSystemNetworkId( answer.networkId );
  network.systemCategory = answer.category;
  if( !answer.name.isEmpty() )
    network.name = answer.name;
  return network;
}