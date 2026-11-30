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

#include "PeerWarnOnce.h"

namespace
{
  constexpr int c_outOfRangeBit = static_cast<int>( Message::Type::NumMessageTypes );
}

static_assert( static_cast<int>( Message::Type::NumMessageTypes ) + 1 <= 64, "PeerWarnOnce keeps one bit per Message::Type, and one for any value out of range, in a quint64" );

bool PeerWarnOnce::first( VNumber peer_id, Message::Type type )
{
  const int value = static_cast<int>( type );
  const int bit_index = ( value >= 0 && value < c_outOfRangeBit ) ? value : c_outOfRangeBit;
  const quint64 bit = quint64( 1 ) << bit_index;
  quint64& warned = m_warned[ peer_id ];
  const bool is_first = ( warned & bit ) == 0;
  warned |= bit;
  return is_first;
}

