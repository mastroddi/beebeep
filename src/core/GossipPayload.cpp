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

#include "GossipPayload.h"
#include "CircleSubjectToken.h"
#include "X25519Utils.h"
#include "WireFlags.h"
#include "WireString.h"

#include <QDataStream>

#include <QHostAddress>
#include <QIODevice>

#include <algorithm>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 2; // 2: the subjects' token lists, after the entries

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** The fewest bytes one entry takes: uuid 16, no address 1, port 2, an empty key's length 4, withdrawn 1. A count the bytes left cannot hold is a truncated stream. */
constexpr qint64 c_minEntryBytes = 16 + 1 + 2 + 4 + 1;

} // anonymous namespace

GossipPayload GossipPayload::peerListAnswer( QList<GossipEntry> entries )
{
  GossipPayload payload;
  const bool is_whole = entries.size() <= c_maxEntries;
  if( !is_whole )
  {
    std::ranges::sort( entries, []( const GossipEntry& a, const GossipEntry& b ) { return a.userUuid < b.userUuid; } );
    entries.resize( c_maxEntries );
  }
  payload.setEntries( entries );
  payload.setFullList( is_whole ); // authoritative only whole: the receiver may drop what this list does not name -- see isFullList()
  return payload;
}

QByteArray GossipPayload::toByteArray() const
{
  Q_ASSERT( m_entries.size() <= c_maxEntries ); // the writer cuts first (Core::sendPeerListTo())
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion << m_fullList << static_cast<qint32>( m_entries.size() );

  for( const GossipEntry& entry : m_entries )
  {
    stream << entry.userUuid;
    WireString::writeAddress( stream, entry.address.hostAddress() );
    const quint8 flags = entry.withdrawn ? 0x01 : 0x00;
    stream << entry.address.hostPort() << entry.e2ePublicKey << flags;
  }
  // **After every entry, never inside one**: an entry's shape is fixed, so a
  // field within it would misread every entry after it in an older reader;
  // a tail is skipped whole.
  for( const GossipEntry& entry : m_entries )
    CircleSubjectToken::writeTo( stream, entry.subjectTokens );

  return bytes;
}

GossipPayload GossipPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return GossipPayload();

  bool full_list = WireFlags::readFirstBit( stream ); // the byte's other bits are a later build's

  qint32 entry_count = 0;
  stream >> entry_count;

  // Bounded by the bytes left, not by c_maxEntries: a longer list is read
  // past, a lying count is a truncated stream (WireList's rule).
  const qint64 bytes_left = stream.device() != nullptr ? stream.device()->bytesAvailable() : 0;
  if( stream.status() != QDataStream::Ok || entry_count < 0 || entry_count > bytes_left / c_minEntryBytes )
    return GossipPayload();

  QList<GossipEntry> entries;
  entries.reserve( std::min( entry_count, c_maxEntries ) );
  if( entry_count > c_maxEntries )
    full_list = false; // never authoritative on a list not kept whole

  for( qint32 i = 0; i < entry_count; ++i )
  {
    GossipEntry entry;
    QHostAddress host_address;
    quint16 host_port = 0;

    stream >> entry.userUuid;
    host_address = WireString::readAddress( stream );
    quint8 flags = 0;
    stream >> host_port >> entry.e2ePublicKey >> flags;
    entry.withdrawn = ( flags & 0x01 ) != 0; // the other bits a later build's

    if( stream.status() != QDataStream::Ok )
      return GossipPayload();

    entry.address = NetworkAddress( host_address, host_port );
    if( !X25519Utils::isPublicKeySized( entry.e2ePublicKey ) )
      entry.e2ePublicKey.clear(); // no key at all rather than one that cannot be one: the entry's route still stands
    if( i < c_maxEntries )
      entries.append( entry );
  }

  // One list per entry read, in their order; a tail cut short is a truncated payload, bytes past it a later build's.
  if( version >= 2 )
  {
    for( qint32 i = 0; i < entry_count; ++i )
    {
      const QList<QByteArray> tokens = CircleSubjectToken::readFrom( stream );
      if( stream.status() != QDataStream::Ok )
        return GossipPayload();
      if( i < entries.size() )
        entries[ i ].subjectTokens = tokens;
    }
  }

  if( ok != nullptr )
    *ok = true;

  GossipPayload payload;
  payload.setEntries( entries );
  payload.setFullList( full_list );
  return payload;
}
