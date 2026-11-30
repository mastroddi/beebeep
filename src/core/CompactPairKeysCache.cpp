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


#include "CompactPairKeysCache.h"
#include "E2EIdentityKeyExchange.h"

CompactPairKeysCache::CompactPairKeysCache( const E2EIdentityKeyExchange& local_identity )
 : m_localIdentity( local_identity )
{
}

const CompactPairKeys* CompactPairKeysCache::keysFor( const QUuid& user, const QByteArray& pinned_key )
{
  auto it = m_keys.find( user );
  if( it != m_keys.end() )
  {
    if( it->second.peerPublicKey() == pinned_key )
      return &it->second;
    m_keys.erase( it );
  }

  bool ok = false;
  CompactPairKeys keys = CompactPairKeys::derive( m_localIdentity, pinned_key, &ok );
  if( !ok )
    return nullptr;
  return &m_keys.try_emplace( user, std::move( keys ) ).first->second;
}

void CompactPairKeysCache::forget( const QUuid& user )
{
  m_keys.erase( user );
}

void CompactPairKeysCache::clear() noexcept
{
  m_keys.clear();
}
