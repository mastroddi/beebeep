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

#include "LocalIdentityStore.h"

#include "Log.h"

#include <QSettings>

namespace
{
/** This installation's uuid, stored once and never derived again. */
constexpr auto c_uuidKey = "Identity/LocalUuid";
/** The account and domain c_uuidKey was derived from; absent for a random uuid. */
constexpr auto c_seedAccountKey = "Identity/LocalUuidAccount";
constexpr auto c_seedDomainKey = "Identity/LocalUuidDomain";
/** The hash of this person's own 5.x installation; present and empty when a start found none. */
constexpr auto c_legacyUserHashKey = "Identity/LegacyUserHash";

QUuid readUuid( const QSettings& settings, const char* key )
{
  return QUuid( settings.value( QLatin1String( key ) ).toString() );
}

/** @brief A uuid for this run only, the stored value left as it is: reached only past storedUuidUnreadable()'s stop. */
QUuid unstoredBesideAnUnreadableOne()
{
  qCWarning( lcCore ) << "LocalIdentityStore: Identity/LocalUuid does not parse -- left as it is, a uuid for this run only";
  return QUuid::createUuid();
}

void store( QSettings& settings, const QUuid& uuid, const LocalIdentity::OsAccountInfo& seed )
{
  settings.setValue( QLatin1String( c_uuidKey ), uuid.toString( QUuid::WithoutBraces ) );
  if( seed.accountName.isEmpty() )
  {
    settings.remove( QLatin1String( c_seedAccountKey ) );
    settings.remove( QLatin1String( c_seedDomainKey ) );
  }
  else
  {
    settings.setValue( QLatin1String( c_seedAccountKey ), seed.accountName );
    settings.setValue( QLatin1String( c_seedDomainKey ), seed.domainName );
  }
  settings.sync();
}

} // anonymous namespace

namespace LocalIdentityStore
{

bool storedUuidUnreadable( const QSettings& settings )
{
  if( !settings.contains( QLatin1String( c_uuidKey ) ) )
    return false; // a first start
  // **Present but no text is no uuid either**: a list (`LocalUuid=a, b`), an
  // @Invalid() or a byte array reads as an empty string, which would pass
  // for absent and have a new uuid written over it.
  const QVariant value = settings.value( QLatin1String( c_uuidKey ) );
  if( value.typeId() != QMetaType::QString )
    return true;
  const QString stored = value.toString();
  return !stored.trimmed().isEmpty() && QUuid( stored ).isNull();
}

LocalIdentityResolution resolve( QSettings& settings, const LocalIdentity::OsAccountInfo& detected,
                                 const std::function<QUuid( const QString&, const QString& )>& derive,
                                 const std::function<bool( const QUuid& )>& holds_database_password,
                                 bool derive_from_account, const QUuid& kept_uuid, bool may_store )
{
  LocalIdentityResolution resolution;

  const QUuid stored = readUuid( settings, c_uuidKey );
  if( !stored.isNull() )
  {
    resolution.uuid = stored;
    resolution.source = LocalIdentityResolution::Source::Stored;
    resolution.seed.accountName = settings.value( QLatin1String( c_seedAccountKey ) ).toString();
    resolution.seed.domainName = settings.value( QLatin1String( c_seedDomainKey ) ).toString();
    resolution.holdsDatabasePassword = holds_database_password && holds_database_password( stored );
    return resolution;
  }
  if( storedUuidUnreadable( settings ) )
  {
    // Neither derived, kept nor generated over it: each would be stored.
    resolution.uuid = unstoredBesideAnUnreadableOne();
    resolution.source = LocalIdentityResolution::Source::Overridden; // this run only, never stored
    return resolution;
  }

  // Only where the account names a person: a verified domain, or a BeeBEEP 5 installation of this account.
  if( derive_from_account )
  {
    LocalIdentityResolution derived;
    derived.seed.accountName = detected.accountName.trimmed();
    derived.seed.domainName = detected.domainName.trimmed();
    derived.uuid = derive ? derive( derived.seed.accountName, derived.seed.domainName ) : QUuid();
    derived.source = LocalIdentityResolution::Source::Derived;
    if( !derived.uuid.isNull() )
    {
      derived.holdsDatabasePassword = holds_database_password && holds_database_password( derived.uuid );
      return derived;
    }
  }

  // The default folder lost while the keyring kept its identity: the same person comes back.
  if( !kept_uuid.isNull() )
  {
    resolution.uuid = kept_uuid;
    resolution.source = LocalIdentityResolution::Source::Kept;
    resolution.holdsDatabasePassword = holds_database_password && holds_database_password( kept_uuid );
    if( may_store )
      store( settings, resolution.uuid, resolution.seed );
    else
      resolution.source = LocalIdentityResolution::Source::Overridden; // this run only: nothing written into the data folder
    return resolution;
  }

  resolution.uuid = QUuid::createUuid();
  if( !may_store )
  {
    resolution.source = LocalIdentityResolution::Source::Overridden; // this run only: nothing written into the data folder
    return resolution;
  }
  resolution.source = LocalIdentityResolution::Source::Generated;
  store( settings, resolution.uuid, resolution.seed );
  return resolution;
}

bool confirm( QSettings& settings, const LocalIdentityResolution& resolution )
{
  if( resolution.uuid.isNull() )
    return false;
  if( resolution.source != LocalIdentityResolution::Source::Derived )
    return false;
  // Never over a stored identity, even a different one: only an explicit reset replaces it.
  if( !readUuid( settings, c_uuidKey ).isNull() || storedUuidUnreadable( settings ) )
    return false;

  store( settings, resolution.uuid, resolution.seed );
  return true;
}

void replace( QSettings& settings, const QUuid& uuid )
{
  store( settings, uuid, LocalIdentity::OsAccountInfo() );
}

std::optional<QString> legacyUserHash( const QSettings& settings )
{
  if( !settings.contains( QLatin1String( c_legacyUserHashKey ) ) )
    return std::nullopt;
  return settings.value( QLatin1String( c_legacyUserHashKey ) ).toString();
}

void setLegacyUserHash( QSettings& settings, const QString& user_hash )
{
  settings.setValue( QLatin1String( c_legacyUserHashKey ), user_hash.isNull() ? QStringLiteral( "" ) : user_hash );
}

QUuid loadOrCreate( QSettings& settings, const std::function<QUuid()>& try_os_account )
{
  QUuid uuid = readUuid( settings, c_uuidKey );
  if( !uuid.isNull() )
    return uuid;

  uuid = try_os_account ? try_os_account() : QUuid();
  if( !uuid.isNull() )
    return uuid;

  if( storedUuidUnreadable( settings ) )
    return unstoredBesideAnUnreadableOne();
  uuid = QUuid::createUuid();
  store( settings, uuid, LocalIdentity::OsAccountInfo() );
  return uuid;
}

} // namespace LocalIdentityStore
