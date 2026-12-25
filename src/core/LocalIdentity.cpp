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

#include "LocalIdentity.h"
#include "WindowsAccountFacts.h"
#include "TextRules.h"

namespace
{

/**
 * BeeBEEP's own fixed UUIDv5 namespace. Generated once (a plain random
 * QUuid, nothing more) and never to change: QUuid::createUuidV5() scopes its
 * hash to this value specifically so that the same seed string hashed by
 * some other application -- or by a future, unrelated use of this same
 * function for a different purpose -- can never collide with a
 * BeeBEEP-local-identity derivation.
 */
const QUuid c_namespaceUuid( QStringLiteral( "{36f35a06-c892-5c47-9401-3495ec740337}" ) );

/** Prefix that makes a relay's derivation distinct from the GUI's for the same OS account -- never to change, or every relay looks like a new peer. */
const QString c_relayIdentityPrefix = QStringLiteral( "beebeep-relay" );

} // anonymous namespace

namespace LocalIdentity
{

QUuid deriveFromString( const QString& seed )
{
  const QString trimmed_seed = seed.trimmed();
  if( trimmed_seed.isEmpty() )
    return QUuid();

  return QUuid::createUuidV5( c_namespaceUuid, trimmed_seed.toUtf8() );
}

QUuid deriveFromAccountAndDomain( const QString& account_name, const QString& domain_name )
{
  const QString trimmed_account = account_name.trimmed();
  if( trimmed_account.isEmpty() )
    return QUuid();

  const QString trimmed_domain = domain_name.trimmed();
  const QString seed = trimmed_domain.isEmpty()
    ? trimmed_account.toLower()
    : QStringLiteral( "%1@%2" ).arg( trimmed_account.toLower(), trimmed_domain.toLower() );

  return deriveFromString( seed );
}

QUuid deriveFromLegacyHash( const QString& user_hash )
{
  const QString trimmed_hash = user_hash.trimmed();
  return trimmed_hash.isEmpty() ? QUuid() : deriveFromString( QLatin1StringView( "legacy-hash:" ) + trimmed_hash );
}

OsAccountInfo accountFromWindowsFacts( const WindowsAccountFacts& facts )
{
  OsAccountInfo account;
  account.hostName = facts.hostName;

  const qsizetype separator = facts.samCompatibleName.indexOf( QLatin1Char( '\\' ) );
  const QString authority = separator > 0 ? facts.samCompatibleName.left( separator ) : QString();
  const QString signed_in = facts.samCompatibleName.mid( separator + 1 );
  account.accountName = signed_in.isEmpty() ? facts.environmentUser : signed_in;

  // A local account of a joined machine signs in as HOST\account: only the domain's own accounts are its identities.
  const bool is_domain_account = facts.joinedToDomain && !facts.joinName.isEmpty() && authority.compare( facts.joinName, Qt::CaseInsensitive ) == 0;
  if( is_domain_account )
  {
    account.domainName = facts.dnsDomain.isEmpty() ? facts.joinName : facts.dnsDomain;
    account.domainVerified = true;
  }
  return account;
}

OsAccountInfo accountToAnnounce( const OsAccountInfo& os_account, const QUuid& local_uuid, bool legacy_bridge_enabled )
{
  OsAccountInfo announced = os_account;
  const QUuid from_account = deriveFromAccountAndDomain( os_account.accountName, os_account.domainName );
  if( !legacy_bridge_enabled || from_account.isNull() || from_account != local_uuid )
  {
    announced.accountName.clear();
    announced.domainName.clear();
  }
  return announced;
}

QUuid tryDeriveFromOsAccount()
{
  const OsAccountInfo account = detectOsAccount();
  return deriveFromAccountAndDomain( account.accountName, account.domainName );
}

QUuid deriveRelayFromAccountAndDomain( const QString& account_name, const QString& domain_name )
{
  const QUuid account_uuid = deriveFromAccountAndDomain( account_name, domain_name );
  if( account_uuid.isNull() )
    return QUuid();

  return deriveFromString( QStringLiteral( "%1/%2" ).arg( c_relayIdentityPrefix, account_uuid.toString( QUuid::WithoutBraces ) ) );
}

QUuid tryDeriveRelayFromOsAccount()
{
  const OsAccountInfo account = detectOsAccount();
  return deriveRelayFromAccountAndDomain( account.accountName, account.domainName );
}

QString tidiedAccountName( const QString& account_name )
{
  QString name = account_name;
  name.replace( QLatin1Char( '.' ), QLatin1Char( ' ' ) ).replace( QLatin1Char( '_' ), QLatin1Char( ' ' ) );
  if( name == name.toUpper() )
    name = name.toLower();
  QStringList words = name.simplified().split( QLatin1Char( ' ' ), Qt::SkipEmptyParts );
  for( QString& word : words )
    word = word.left( 1 ).toUpper() + word.mid( 1 );
  return TextRules::cleanNameToWholeWords( words.join( QLatin1Char( ' ' ) ) );
}

bool isAccountsOwnName( const QString& name, const QString& account_name )
{
  return !account_name.isEmpty() && ( name.compare( account_name, Qt::CaseInsensitive ) == 0
                                      || name.compare( tidiedAccountName( account_name ), Qt::CaseInsensitive ) == 0 );
}

User suggestLocalUser( const std::function<OsAccountInfo()>& detect )
{
  const OsAccountInfo account = detect ? detect() : OsAccountInfo();

  User user( ID_LOCAL_USER, deriveFromAccountAndDomain( account.accountName, account.domainName ) );

  // The nickname is a mutable, user-facing suggestion the user is free to
  // change; systemAccount()/domainName()/localHostName() are stable system
  // facts kept separately for diagnostics (see UserSystemInfo), regardless
  // of whatever the user later renames themselves to.
  const QString nickname = account.accountName.trimmed();
  if( !nickname.isEmpty() )
  {
    user.profile().setDisplayName( tidiedAccountName( nickname ) ); // an OS account can hold anything -- never refused: FirstRunScreen.qml asks for a valid one
    user.systemInfo().setSystemAccount( nickname );
  }

  const QString domain = account.domainName.trimmed();
  if( !domain.isEmpty() )
    user.systemInfo().setDomainName( domain );

  const QString host = account.hostName.trimmed();
  if( !host.isEmpty() )
    user.systemInfo().setLocalHostName( host );

  return user;
}

} // namespace LocalIdentity
