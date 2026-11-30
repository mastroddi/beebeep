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

#include "ProfileSharing.h"
#include "User.h"
#include "UserIdentityPayload.h"
#include "UserProfilePayload.h"

#include <QJsonObject>

namespace
{

/** @brief A profile with a value in every field, each one a cleaned text that survives the payloads' own cleaning unchanged. */
UserProfile probeProfile()
{
  UserProfile profile;
  profile.setDisplayName( QStringLiteral( "Probe" ) );
  profile.setFirstName( QStringLiteral( "First" ) );
  profile.setLastName( QStringLiteral( "Last" ) );
  profile.setBirthDate( QDate( 1970, 1, 2 ) );
  profile.setEmail( QStringLiteral( "probe@example.org" ) );
  profile.setPhoneNumber( QStringLiteral( "123" ) );
  profile.setLocation( QStringLiteral( "Here" ) );
  profile.setInfo( QStringLiteral( "Info" ) );
  profile.setColor( QStringLiteral( "#123456" ) );
  return profile;
}

/** @brief profile's fields by their persisted keys -- User::toJsonObject()'s own, the ones the console uses too. */
QJsonObject fieldsOf( const UserProfile& profile )
{
  User user( ID_INVALID );
  user.setProfile( profile );
  QJsonObject fields = user.toJsonObject().value( QStringLiteral( "profile" ) ).toObject();
  fields.remove( QStringLiteral( "lastModified" ) ); // versions, not values
  fields.remove( QStringLiteral( "detailsLastModified" ) );
  return fields;
}

QStringList computeContactsOnlyFields()
{
  const UserProfile probe = probeProfile();
  const QJsonObject sent = fieldsOf( probe );
  const QJsonObject to_everyone = fieldsOf( UserIdentityPayload::fromByteArray( UserIdentityPayload( probe ).toByteArray() ).profile() );
  const QJsonObject to_contacts = fieldsOf( UserProfilePayload::fromByteArray( UserProfilePayload( probe ).toByteArray() ).profile() );

  QStringList keys;
  for( auto it = sent.constBegin(); it != sent.constEnd(); ++it )
  {
    if( to_contacts.value( it.key() ) == it.value() && to_everyone.value( it.key() ) != it.value() )
      keys.append( it.key() );
  }
  return keys;
}

} // anonymous namespace

namespace ProfileSharing
{

const QStringList& contactsOnlyFields()
{
  static const QStringList fields = computeContactsOnlyFields();
  return fields;
}

} // namespace ProfileSharing
