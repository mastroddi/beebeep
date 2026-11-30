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

#include "UserIdentityPayload.h"
#include "IdentityCardsPayload.h"
#include "WireString.h"
#include "TextRules.h"

#include <QDataStream>
#include <QIODevice>

namespace
{

/** Network format revision. Bumped whenever a field is appended at the end, never for a changed meaning. */
constexpr quint8 c_formatVersion = 1;

/** The oldest format this reader accepts: every later version only appends fields, and a newer payload is never refused on its version byte alone. */
constexpr quint8 c_oldestReadableVersion = 1;

/** Same null-as-zero convention as UserProfilePayload/UserIdentityRequestPayload. */
constexpr qint64 c_neverModifiedMarker = 0;

} // anonymous namespace

UserIdentityPayload::UserIdentityPayload( const QString& display_name, const QString& color_hex, const QDateTime& last_modified, const QByteArray& e2e_public_key )
  : m_displayName( display_name ), m_colorHex( color_hex ), m_lastModified( last_modified ), m_e2ePublicKey( e2e_public_key )
{
}

UserIdentityPayload::UserIdentityPayload( const UserProfile& profile, const QByteArray& e2e_public_key )
  : UserIdentityPayload( profile.displayName(), profile.color(), profile.lastModified(), e2e_public_key )
{
}

UserProfile UserIdentityPayload::profile() const
{
  UserProfile profile;
  profile.setDisplayName( m_displayName );
  profile.setColor( m_colorHex );
  profile.setLastModified( m_lastModified );
  return profile;
}

void UserIdentityPayload::setSigningKey( const QByteArray& signing_public_key, const QByteArray& binding_signature )
{
  const bool both = !signing_public_key.isEmpty() && !binding_signature.isEmpty();
  m_signingPublicKey = both ? signing_public_key : QByteArray();
  m_bindingSignature = both ? binding_signature : QByteArray();
}

QByteArray UserIdentityPayload::toByteArray() const
{
  const qint64 last_modified_msecs = m_lastModified.isValid()
    ? m_lastModified.toMSecsSinceEpoch() : c_neverModifiedMarker;

  QByteArray bytes;
  QDataStream stream( &bytes, QIODevice::WriteOnly );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  stream << c_formatVersion;
  WireString::writeName( stream, m_displayName );
  WireString::writeId( stream, m_colorHex );
  stream << last_modified_msecs
         << m_e2ePublicKey
         << m_signingPublicKey
         << m_bindingSignature
         << m_identityCard;

  return bytes;
}

UserIdentityPayload UserIdentityPayload::fromByteArray( const QByteArray& bytes, bool* ok )
{
  if( ok != nullptr )
    *ok = false;

  QDataStream stream( bytes );
  stream.setByteOrder( QDataStream::BigEndian );
  stream.setVersion( QDataStream::Qt_6_0 );

  quint8 version = 0;
  stream >> version;

  if( stream.status() != QDataStream::Ok || version < c_oldestReadableVersion )
    return UserIdentityPayload();

  qint64 last_modified_msecs = c_neverModifiedMarker;
  QByteArray e2e_public_key;

  const QString display_name = WireString::readName( stream );
  const QString color_hex = WireString::readId( stream );
  stream >> last_modified_msecs >> e2e_public_key;

  QByteArray signing_public_key;
  QByteArray binding_signature;
  stream >> signing_public_key >> binding_signature;
  QByteArray identity_card;
  stream >> identity_card;
  if( identity_card.size() > IdentityCardsPayload::maxCardBytes() )
    identity_card.clear(); // a card no reader keeps: the rest of the identity still applies

  if( stream.status() != QDataStream::Ok )
    return UserIdentityPayload();

  if( ok != nullptr )
    *ok = true;

  const QDateTime last_modified = last_modified_msecs == c_neverModifiedMarker
    ? QDateTime() : QDateTime::fromMSecsSinceEpoch( last_modified_msecs );

  // Peer data: cleaned and cut to the limits, never refused -- see TextRules.
  UserIdentityPayload payload( TextRules::cleanName( display_name ), color_hex, last_modified, e2e_public_key );
  payload.setSigningKey( signing_public_key, binding_signature );
  payload.setIdentityCard( identity_card );
  return payload;
}
