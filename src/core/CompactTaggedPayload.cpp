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


#include "CompactTaggedPayload.h"
#include "CompactEnvelopeKind.h"
#include "CompactPairKeys.h"

#include <QRandomGenerator>

#include <openssl/crypto.h>

#include <algorithm>
#include <array>

namespace
{

/** Format revision: fields grow inside the content, which runs to the end. */
constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_oldestReadableVersion = 1;

constexpr qsizetype c_headerSize = 3; // version, kind, slot count
constexpr qsizetype c_maxSlots = 255; // what the count byte can say

[[nodiscard]] QByteArray randomSlot()
{
  std::array<quint32, 2> words{};
  QRandomGenerator::system()->fillRange( words.data(), static_cast<qsizetype>( words.size() ) );
  return QByteArray( reinterpret_cast<const char*>( words.data() ), CompactTaggedPayload::c_slotSize );
}

} // anonymous namespace

CompactTaggedPayload::CompactTaggedPayload( quint8 content_kind, const QByteArray& content )
 : m_contentKind( content_kind ),
   m_content( content )
{
  m_afterSlots.append( static_cast<char>( content_kind ) );
  m_afterSlots.append( content );
}

bool CompactTaggedPayload::addRecipient( const CompactPairKeys& keys )
{
  if( !keys.isValid() || m_slots.size() >= c_slotCount )
    return false;
  m_slots.append( keys.macFromLocal( m_afterSlots ).left( c_slotSize ) );
  return true;
}

void CompactTaggedPayload::fillUnusedSlots()
{
  while( m_slots.size() < c_slotCount )
    m_slots.append( randomSlot() );
}

bool CompactTaggedPayload::fillUnusedSlotsWith( const QByteArray& filler )
{
  const qsizetype left = std::max<qsizetype>( 0, c_slotCount - m_slots.size() );
  if( filler.size() != left * c_slotSize )
    return false;
  for( qsizetype i = 0; i < left; ++i )
    m_slots.append( filler.mid( i * c_slotSize, c_slotSize ) );
  return true;
}

bool CompactTaggedPayload::isFromPeer( const CompactPairKeys& keys ) const
{
  if( !keys.isValid() )
    return false;
  const QByteArray expected = keys.macFromPeer( m_afterSlots ).left( c_slotSize );
  bool found = false;
  for( const QByteArray& slot : m_slots ) // every slot compared, found or not
    found = ( CRYPTO_memcmp( expected.constData(), slot.constData(), static_cast<std::size_t>( c_slotSize ) ) == 0 ) || found;
  return found;
}

QByteArray CompactTaggedPayload::toByteArray() const
{
  if( m_contentKind == 0 || m_slots.size() > c_maxSlots )
    return QByteArray();

  QByteArray bytes;
  bytes.reserve( c_headerSize + m_slots.size() * c_slotSize + m_afterSlots.size() );
  bytes.append( static_cast<char>( c_formatVersion ) );
  bytes.append( static_cast<char>( CompactEnvelopeKind::Tagged ) );
  bytes.append( static_cast<char>( m_slots.size() ) );
  for( const QByteArray& slot : m_slots )
    bytes.append( slot );
  bytes.append( m_afterSlots );
  return bytes;
}

CompactTaggedPayload CompactTaggedPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  if( bytes.size() < c_headerSize + 1 )
    return CompactTaggedPayload();
  const quint8 version = static_cast<quint8>( bytes.at( 0 ) );
  if( version < c_oldestReadableVersion || static_cast<quint8>( bytes.at( 1 ) ) != static_cast<quint8>( CompactEnvelopeKind::Tagged ) )
    return CompactTaggedPayload();

  const qsizetype slot_count = static_cast<quint8>( bytes.at( 2 ) );
  const qsizetype content_offset = c_headerSize + slot_count * c_slotSize;
  if( bytes.size() < content_offset + 1 )
    return CompactTaggedPayload();

  CompactTaggedPayload payload;
  payload.m_contentKind = static_cast<quint8>( bytes.at( content_offset ) );
  if( payload.m_contentKind == 0 )
    return CompactTaggedPayload();
  payload.m_content = bytes.mid( content_offset + 1 );
  payload.m_afterSlots = bytes.mid( content_offset );
  payload.m_slots.reserve( slot_count );
  for( qsizetype i = 0; i < slot_count; ++i )
    payload.m_slots.append( bytes.mid( c_headerSize + i * c_slotSize, c_slotSize ) );

  if( ok != nullptr )
    *ok = true;
  return payload;
}
