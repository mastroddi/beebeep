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

#include "SmartWaitingLine.h"

#include <algorithm>

WaitingLine SmartWaitingLine::summarize( const WaitingMessages& waiting )
{
  WaitingLine line;
  line.messageCount = waiting.messageCount;

  QList<WaitingRecipient> waited_for;
  for( const WaitingRecipient& recipient : waiting.recipients )
  {
    if( recipient.reason != WaitingReason::Leaving )
      waited_for.append( recipient );
  }
  if( waiting.messageCount == 0 || waited_for.isEmpty() )
    return line;

  const auto any_is = [ &waited_for ]( WaitingReason reason )
  {
    return std::any_of( waited_for.cbegin(), waited_for.cend(), [ reason ]( const WaitingRecipient& recipient ) { return recipient.reason == reason; } );
  };
  const auto all_are = [ &waited_for ]( WaitingReason reason )
  {
    return std::all_of( waited_for.cbegin(), waited_for.cend(), [ reason ]( const WaitingRecipient& recipient ) { return recipient.reason == reason; } );
  };

  if( any_is( WaitingReason::NetworkDown ) )
  {
    line.reason = WaitingReason::NetworkDown;
    return line; // our side: nobody to name
  }
  // Waiting for the person comes first: nothing on the network will move those copies.
  if( any_is( WaitingReason::KeyChangeUnconfirmed ) )
  {
    line.reason = WaitingReason::KeyChangeUnconfirmed;
    waited_for.removeIf( []( const WaitingRecipient& recipient ) { return recipient.reason != WaitingReason::KeyChangeUnconfirmed; } );
  }
  else
  {
    line.reason = all_are( WaitingReason::OutOfSight ) ? WaitingReason::OutOfSight : WaitingReason::Offline;
  }

  for( const WaitingRecipient& recipient : std::as_const( waited_for ) )
  {
    if( line.namedIds.size() < c_namedRecipientsMax )
      line.namedIds.append( recipient.userId );
    else
      ++line.othersCount;
  }
  if( waited_for.size() == 1 && waited_for.first().reason == WaitingReason::Offline )
    line.offlineSince = waited_for.first().offlineSince;
  return line;
}
