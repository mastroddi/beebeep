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

#include "UserAvatarPayload.h"
#include "PngImage.h"
#include "WireFlags.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** Same null-as-zero convention as UserAvatarRequestPayload. */
constexpr qint64 c_neverModifiedMarker = 0;

} // anonymous namespace

UserAvatarPayload::UserAvatarPayload( const UserAvatar& avatar )
  : m_avatar( avatar )
{
}

QByteArray UserAvatarPayload::toByteArray() const
{
  const qint64 last_modified_msecs = m_avatar.lastModified().isValid()
    ? m_avatar.lastModified().toMSecsSinceEpoch() : c_neverModifiedMarker;

  // See class comment: only a Photo can actually be sent -- Video/Voice
  // reference a local filePath that a remote peer could never resolve.
  const bool has_avatar = m_avatar.avatar().isValid() && m_avatar.avatar().isPhoto();

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion << last_modified_msecs << has_avatar;

  if( has_avatar )
  {
    stream << m_avatar.avatar().hash() << m_avatar.avatar().thumbnailPng();
  }

  return bytes;
}

UserAvatarPayload UserAvatarPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return UserAvatarPayload();

  qint64 last_modified_msecs = c_neverModifiedMarker;
  stream >> last_modified_msecs;
  const bool has_avatar = WireFlags::readFirstBit( stream ); // the byte's other bits are a later build's: never an avatar that is not there

  if( stream.status() != QDataStream::Ok )
    return UserAvatarPayload();

  UserAvatar avatar;
  avatar.setLastModified( last_modified_msecs == c_neverModifiedMarker
    ? QDateTime() : QDateTime::fromMSecsSinceEpoch( last_modified_msecs ) );

  if( has_avatar )
  {
    QByteArray hash;
    QByteArray png_bytes;
    stream >> hash >> png_bytes;

    if( stream.status() != QDataStream::Ok )
      return UserAvatarPayload();

    // Never decoded here: bytes that are not an avatar-sized PNG are
    // dropped (no picture), the rest of the payload still applies.
    if( PngImage::isAcceptableAvatar( png_bytes ) )
      avatar.setAvatar( UserMedia::fromPeerPhoto( png_bytes, hash ) );
  }

  if( ok != nullptr )
    *ok = true;

  return UserAvatarPayload( avatar );
}
