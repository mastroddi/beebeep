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


#include "CompactShortId.h"

#include <QCryptographicHash>

namespace
{

/** The domain label of the hash: fixed for ever, the id of a key never changes. */
constexpr char c_label[] = "beebeep-short-id-v1";

} // anonymous namespace

CompactShortId::CompactShortId()
 : m_bytes( c_size, '\0' )
{
}

CompactShortId CompactShortId::fromSigningKey( const QByteArray& signing_public_key )
{
  if( signing_public_key.isEmpty() )
    return CompactShortId();

  QCryptographicHash hash( QCryptographicHash::Sha256 );
  hash.addData( QByteArrayView( c_label ) );
  hash.addData( signing_public_key );

  CompactShortId id;
  id.m_bytes = hash.result().left( c_size );
  return id;
}

CompactShortId CompactShortId::fromBytes( const QByteArray& bytes )
{
  CompactShortId id;
  if( bytes.size() == c_size )
    id.m_bytes = bytes;
  return id;
}

bool CompactShortId::isNull() const noexcept
{
  return m_bytes.count( '\0' ) == c_size;
}
