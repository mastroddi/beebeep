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


#include "CompactLinkPresencePayload.h"
#include "CompactContentKind.h"
#include "CompactEnvelopeKind.h"
#include "CompactMeshRouter.h"
#include "CompactPresencePayload.h"
#include "CompactTaggedPayload.h"

#include <limits>

namespace
{

/** Format revision: fields are only ever appended after the presence. */
constexpr quint8 c_formatVersion = 1;
constexpr quint8 c_oldestReadableVersion = 1;

/** The version, kind and length bytes before the presence. */
constexpr qsizetype c_headerSize = 3;

} // anonymous namespace

CompactLinkPresencePayload::CompactLinkPresencePayload( const QByteArray& presence )
 : m_presence( presence )
{
}

QByteArray CompactLinkPresencePayload::toByteArray() const
{
  if( m_presence.isEmpty() || m_presence.size() > std::numeric_limits<quint8>::max() || c_headerSize + m_presence.size() > CompactMeshRouter::c_maxEnvelopeSize )
    return QByteArray();
  QByteArray bytes;
  bytes.reserve( c_headerSize + m_presence.size() );
  bytes.append( static_cast<char>( c_formatVersion ) );
  bytes.append( static_cast<char>( CompactEnvelopeKind::LinkPresence ) );
  bytes.append( static_cast<char>( m_presence.size() ) );
  bytes.append( m_presence );
  return bytes;
}

CompactLinkPresencePayload CompactLinkPresencePayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;
  if( bytes.size() < c_headerSize || static_cast<quint8>( bytes.at( 0 ) ) < c_oldestReadableVersion
      || static_cast<quint8>( bytes.at( 1 ) ) != static_cast<quint8>( CompactEnvelopeKind::LinkPresence ) )
    return CompactLinkPresencePayload();
  const qsizetype size = static_cast<quint8>( bytes.at( 2 ) );
  if( size == 0 || bytes.size() < c_headerSize + size )
    return CompactLinkPresencePayload();
  if( ok != nullptr )
    *ok = true;
  return CompactLinkPresencePayload( bytes.mid( c_headerSize, size ) );
}

QByteArray CompactLinkPresencePayload::beaconIdOf( const QByteArray& presence )
{
  bool ok = false;
  const CompactTaggedPayload tagged = CompactTaggedPayload::fromByteArray( presence, &ok );
  if( !ok || tagged.contentKind() != static_cast<quint8>( CompactContentKind::Presence ) )
    return QByteArray();
  const CompactPresencePayload content = CompactPresencePayload::fromByteArray( tagged.content(), &ok );
  return ok ? content.beaconId() : QByteArray();
}
