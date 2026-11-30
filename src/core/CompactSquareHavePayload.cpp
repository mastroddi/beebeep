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



#include "CompactSquareHavePayload.h"
#include "CompactEnvelopeKind.h"

#include <algorithm>

namespace
{

/** Format revision: fields are only ever appended after the keys. */
constexpr quint8 c_formatVersion = 1;

/** The version, kind and count bytes before the keys. */
constexpr qsizetype c_headerSize = 3;

} // anonymous namespace

CompactSquareHavePayload::CompactSquareHavePayload( const QList<QByteArray>& keys )
{
  for( const QByteArray& key : keys )
  {
    if( m_keys.size() >= c_maxKeys )
      break;
    if( key.size() == c_keySize )
      m_keys.append( key );
  }
}

QByteArray CompactSquareHavePayload::toByteArray() const
{
  QByteArray bytes;
  bytes.reserve( c_headerSize + m_keys.size() * c_keySize );
  bytes.append( static_cast<char>( c_formatVersion ) );
  bytes.append( static_cast<char>( CompactEnvelopeKind::LinkSquareHave ) );
  bytes.append( static_cast<char>( m_keys.size() ) );
  for( const QByteArray& key : m_keys )
    bytes.append( key );
  return bytes;
}

CompactSquareHavePayload CompactSquareHavePayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  if( bytes.size() < c_headerSize || static_cast<quint8>( bytes.at( 0 ) ) == 0
      || static_cast<quint8>( bytes.at( 1 ) ) != static_cast<quint8>( CompactEnvelopeKind::LinkSquareHave ) )
    return CompactSquareHavePayload();
  const qsizetype count = std::min<qsizetype>( static_cast<quint8>( bytes.at( 2 ) ), ( bytes.size() - c_headerSize ) / c_keySize );
  CompactSquareHavePayload payload;
  for( qsizetype i = 0; i < count; ++i )
    payload.m_keys.append( bytes.mid( c_headerSize + i * c_keySize, c_keySize ) );
  if( ok != nullptr )
    *ok = true;
  return payload;
}
