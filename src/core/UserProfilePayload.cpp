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

#include "UserProfilePayload.h"
#include "TextRules.h"
#include "WireString.h"
#include "WireText.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** The flags byte: set when the info's bytes are UTF-16 BE (WireText), clear for UTF-8. */
constexpr quint8 c_flagInfoUtf16 = 0x01;

/** Same null-as-zero convention as UserProfileRequestPayload. */
constexpr qint64 c_neverModifiedMarker = 0;

} // anonymous namespace

UserProfilePayload::UserProfilePayload( const UserProfile& profile )
  : m_profile( profile )
{
}

QByteArray UserProfilePayload::toByteArray() const
{
  const qint64 last_modified_msecs = m_profile.lastModified().isValid()
    ? m_profile.lastModified().toMSecsSinceEpoch() : c_neverModifiedMarker;

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  // Names and contact details in UTF-8 (WireString); the info, which a
  // person writes at length, in the shorter of UTF-8 and UTF-16 (WireText).
  bool info_is_utf16 = false;
  const QByteArray info_bytes = WireText::encode( m_profile.info(), &info_is_utf16 );
  stream << c_formatVersion << static_cast<quint8>( info_is_utf16 ? c_flagInfoUtf16 : 0 );
  WireString::writeName( stream, m_profile.displayName() );
  WireString::writeName( stream, m_profile.firstName() );
  WireString::writeName( stream, m_profile.lastName() );
  stream << m_profile.birthDate();
  WireString::writeName( stream, m_profile.email() );
  WireString::writeName( stream, m_profile.phoneNumber() );
  WireString::writeName( stream, m_profile.location() );
  stream << info_bytes;
  WireString::writeId( stream, m_profile.color() );
  stream << last_modified_msecs;

  return bytes;
}

UserProfilePayload UserProfilePayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return UserProfilePayload();

  quint8 flags = 0;
  stream >> flags;
  const QString display_name = WireString::readName( stream );
  const QString first_name = WireString::readName( stream );
  const QString last_name = WireString::readName( stream );
  QDate birth_date;
  stream >> birth_date;
  const QString email = WireString::readName( stream );
  const QString phone_number = WireString::readName( stream );
  const QString location = WireString::readName( stream );
  QByteArray info_bytes;
  stream >> info_bytes;
  const QString info = WireText::decode( info_bytes, ( flags & c_flagInfoUtf16 ) != 0 );
  const QString color = WireString::readId( stream );
  qint64 last_modified_msecs = c_neverModifiedMarker;
  stream >> last_modified_msecs;

  if( stream.status() != QDataStream::Ok )
    return UserProfilePayload();

  UserProfile profile;
  profile.setDisplayName( display_name );
  profile.setFirstName( first_name );
  profile.setLastName( last_name );
  profile.setBirthDate( birth_date );
  profile.setEmail( email );
  profile.setPhoneNumber( phone_number );
  profile.setLocation( location );
  profile.setInfo( info );
  profile.setColor( color );
  profile.setLastModified( last_modified_msecs == c_neverModifiedMarker
    ? QDateTime() : QDateTime::fromMSecsSinceEpoch( last_modified_msecs ) );
  // Peer data: cleaned and cut to the limits, never refused -- see TextRules.
  profile = TextRules::cleanProfile( profile );

  if( ok != nullptr )
    *ok = true;

  return UserProfilePayload( profile );
}
