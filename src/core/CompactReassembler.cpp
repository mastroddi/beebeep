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


#include "CompactReassembler.h"
#include "CompactFragmentPayload.h"

#include <algorithm>

namespace
{

/** How long a group waits for its pieces, from its first one, until setLimits(). */
constexpr qint64 c_defaultHoldMsecs = 10 * 60 * 1000;

/** The most groups waiting at once, until setLimits(). */
constexpr qsizetype c_defaultMaxGroups = 32;

} // anonymous namespace

CompactReassembler::CompactReassembler( int max_pieces )
 : m_maxPieces( std::clamp( max_pieces, 1, CompactFragmentPayload::c_maxPieces ) ),
   m_holdMsecs( c_defaultHoldMsecs ),
   m_maxGroups( c_defaultMaxGroups )
{
}

void CompactReassembler::setLimits( qint64 hold_msecs, int max_groups ) noexcept
{
  m_holdMsecs = std::max<qint64>( hold_msecs, 1 );
  m_maxGroups = std::max( max_groups, 1 );
}

QByteArray CompactReassembler::add( const QByteArray& source, const CompactFragmentPayload& piece, qint64 now_msecs )
{
  if( !piece.isWellFormed() || piece.count() > m_maxPieces )
    return QByteArray();
  if( piece.count() == 1 )
    return piece.bytes();

  expire( now_msecs );

  const Key key( source, piece.group() );
  auto it = m_pending.find( key );
  if( it != m_pending.end() && it->pieces.size() != piece.count() )
  {
    m_pending.erase( it );
    it = m_pending.end();
  }
  if( it == m_pending.end() )
  {
    while( m_pending.size() >= m_maxGroups )
      dropOldest();
    Pending pending;
    pending.firstSeenMsecs = now_msecs;
    pending.pieces.resize( piece.count() );
    it = m_pending.insert( key, pending );
  }

  QByteArray& slot = it->pieces[ piece.index() ];
  if( !slot.isEmpty() )
    return QByteArray(); // a duplicate: the first one stays
  slot = piece.bytes();
  if( ++it->received < it->pieces.size() )
    return QByteArray();

  QByteArray whole;
  for( const QByteArray& bytes : std::as_const( it->pieces ) )
    whole.append( bytes );
  m_pending.erase( it );
  return whole;
}

void CompactReassembler::expire( qint64 now_msecs )
{
  m_pending.removeIf( [ this, now_msecs ]( const auto& entry ) { return now_msecs - entry.value().firstSeenMsecs >= m_holdMsecs; } );
}

void CompactReassembler::dropOldest()
{
  const auto oldest = std::min_element( m_pending.cbegin(), m_pending.cend(),
                                        []( const Pending& a, const Pending& b ) { return a.firstSeenMsecs < b.firstSeenMsecs; } );
  if( oldest != m_pending.cend() )
    m_pending.erase( oldest );
}
