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



#include "AnnounceBindingPayload.h"
#include "SigningIdentity.h"
#include "SigningLabels.h"

#include <QDataStream>
#include <QIODevice>

#include <algorithm>

namespace
{
/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** Same null-as-zero convention as every other payload's timestamp. */
constexpr qint64 c_neverModifiedMarker = 0;

[[nodiscard]] qint64 toWire( const QDateTime& date_time ) noexcept
{
  return date_time.isValid() ? date_time.toMSecsSinceEpoch() : c_neverModifiedMarker;
}

[[nodiscard]] QDateTime fromWire( qint64 msecs )
{
  return msecs == c_neverModifiedMarker ? QDateTime() : QDateTime::fromMSecsSinceEpoch( msecs );
}
} // anonymous namespace

QByteArray AnnounceBindingPayload::toByteArray() const
{
  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  const qsizetype count = std::min<qsizetype>( m_entries.size(), c_maxEntries );
  stream << c_formatVersion << static_cast<quint8>( count );
  // Lengths written by hand: QDataStream writes a null QByteArray's as 0xFFFFFFFF, which no reader takes.
  const auto write_bytes = [ &stream ]( const QByteArray& value )
  {
    stream << static_cast<quint32>( value.size() );
    stream.writeRawData( value.constData(), static_cast<int>( value.size() ) );
  };
  for( qsizetype i = 0; i < count; ++i )
  {
    write_bytes( m_entries.at( i ).id );
    stream << m_entries.at( i ).takesOverInSecs;
    write_bytes( m_entries.at( i ).proof );
  }
  stream << toWire( m_profileVersion ) << toWire( m_avatarVersion );
  return bytes;
}

AnnounceBindingPayload AnnounceBindingPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  quint8 count = 0;
  stream >> version >> count;
  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion || count > c_maxEntries )
    return AnnounceBindingPayload();

  AnnounceBindingPayload payload;
  for( int i = 0; i < count; ++i )
  {
    AnnounceBindingEntry entry;
    quint32 id_length = 0;
    stream >> id_length;
    if( stream.status() != QDataStream::Ok || id_length > static_cast<quint32>( stream.device()->bytesAvailable() ) )
      return AnnounceBindingPayload(); // a length past the bytes left: truncated, never allocated
    entry.id.resize( static_cast<qsizetype>( id_length ) );
    if( id_length > 0 && stream.readRawData( entry.id.data(), static_cast<int>( id_length ) ) != static_cast<int>( id_length ) )
      return AnnounceBindingPayload();
    stream >> entry.takesOverInSecs;
    quint32 proof_length = 0;
    stream >> proof_length;
    if( stream.status() != QDataStream::Ok || proof_length > static_cast<quint32>( stream.device()->bytesAvailable() ) )
      return AnnounceBindingPayload();
    entry.proof.resize( static_cast<qsizetype>( proof_length ) );
    if( proof_length > 0 && stream.readRawData( entry.proof.data(), static_cast<int>( proof_length ) ) != static_cast<int>( proof_length ) )
      return AnnounceBindingPayload();
    if( entry.id.size() == c_idSize && entry.proof.size() == c_proofSize )
      payload.m_entries.append( entry );
  }

  qint64 profile_version_msecs = c_neverModifiedMarker;
  qint64 avatar_version_msecs = c_neverModifiedMarker;
  stream >> profile_version_msecs >> avatar_version_msecs;
  if( stream.status() != QDataStream::Ok )
    return AnnounceBindingPayload();
  payload.m_profileVersion = fromWire( profile_version_msecs );
  payload.m_avatarVersion = fromWire( avatar_version_msecs );

  if( ok != nullptr )
    *ok = true;
  return payload;
}

QByteArray AnnounceBindingPayload::proofOf( const SigningIdentity& id_key, const QUuid& owner )
{
  QByteArray proof;
  if( !id_key.isValid() || owner.isNull() || !id_key.sign( SigningLabels::c_announceBinding, owner.toRfc4122(), proof ) )
    return QByteArray();
  return proof;
}

bool AnnounceBindingPayload::provesOwner( const AnnounceBindingEntry& entry, const QUuid& owner )
{
  return !owner.isNull() && SigningIdentity::verify( entry.id, SigningLabels::c_announceBinding, owner.toRfc4122(), entry.proof );
}
