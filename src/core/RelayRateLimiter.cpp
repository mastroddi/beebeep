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

#include "RelayRateLimiter.h"

#include <algorithm>

RelayRateLimiter::RelayRateLimiter( int envelopes_per_tick, int envelope_burst, qint64 bytes_per_tick, qint64 byte_burst, int max_origins )
  : m_envelopesPerTick( envelopes_per_tick )
  , m_envelopeBurst( envelope_burst )
  , m_bytesPerTick( bytes_per_tick )
  , m_byteBurst( byte_burst )
  , m_maxOrigins( max_origins )
{
}

bool RelayRateLimiter::tryConsume( const QUuid& origin_uuid, qint64 envelope_bytes )
{
  auto it = m_buckets.find( origin_uuid );
  if( it == m_buckets.end() )
  {
    if( m_buckets.size() >= m_maxOrigins )
      return false;
    it = m_buckets.insert( origin_uuid, Buckets{ m_envelopeBurst, m_byteBurst } );
  }

  if( it->envelopes < 1 || it->bytes < envelope_bytes )
    return false;

  --it->envelopes;
  it->bytes -= envelope_bytes;
  return true;
}

bool RelayRateLimiter::canConsume( const QUuid& origin_uuid, qint64 envelope_bytes ) const
{
  const auto it = m_buckets.constFind( origin_uuid );
  if( it == m_buckets.constEnd() )
    return m_buckets.size() < m_maxOrigins && m_envelopeBurst >= 1 && m_byteBurst >= envelope_bytes;
  return it->envelopes >= 1 && it->bytes >= envelope_bytes;
}

void RelayRateLimiter::setLimits( int envelopes_per_tick, int envelope_burst, qint64 bytes_per_tick, qint64 byte_burst )
{
  m_envelopesPerTick = envelopes_per_tick;
  m_envelopeBurst = envelope_burst;
  m_bytesPerTick = bytes_per_tick;
  m_byteBurst = byte_burst;
  for( Buckets& buckets : m_buckets )
  {
    buckets.envelopes = std::min( buckets.envelopes, m_envelopeBurst );
    buckets.bytes = std::min( buckets.bytes, m_byteBurst );
  }
}

void RelayRateLimiter::onTick()
{
  for( auto it = m_buckets.begin(); it != m_buckets.end(); )
  {
    it->envelopes = static_cast<int>( std::min<qint64>( qint64( it->envelopes ) + m_envelopesPerTick, m_envelopeBurst ) ); // in 64 bits: any refill the store accepts
    it->bytes = std::min( it->bytes + m_bytesPerTick, m_byteBurst );
    const bool full_again = it->envelopes == m_envelopeBurst && it->bytes == m_byteBurst;
    it = full_again ? m_buckets.erase( it ) : std::next( it );
  }
}

int RelayRateLimiter::trackedOrigins() const noexcept
{
  return static_cast<int>( m_buckets.size() );
}
