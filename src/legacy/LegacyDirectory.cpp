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

#include "LegacyDirectory.h"
#include "LocalIdentity.h"
#include "Log.h"
#include "LogText.h"

#include <QSet>

#include <algorithm>

namespace
{

/** Seed prefix of an old user known only by its hash; shared with every uuid already derived from it, never change it. */
constexpr QLatin1StringView c_userHashSeedPrefix( "legacy-hash:" );

/** Seed prefix of a group born on the old side; never change it. */
constexpr QLatin1StringView c_groupSeedPrefix( "legacy-group:" );

constexpr QLatin1StringView c_placeholderNicknamePrefix( "BeeBEEP " );

constexpr int c_placeholderHexDigits = 8;

} // anonymous namespace


bool LegacyDirectory::open( const QString& db_path, const QByteArray& password )
{
  m_users.clear();
  m_listedOnlyOrder.clear();
  m_groups.clear();
  m_addresses.clear();

  if( !m_database.open( db_path, password ) )
  {
    qCWarning( lcNetwork ) << "LegacyDirectory could not open" << qPrintable( LogText::ownPath( db_path ) ) << "-- running in memory only, what earlier runs learned is unavailable";
    return false;
  }

  m_listedOnlyOrder.clear();
  const QList<LegacyUserRecord> users = m_database.loadUsers();
  for( const LegacyUserRecord& record : users )
  {
    m_users.insert( record.uuid, record );
    if( record.isListedOnly )
      m_listedOnlyOrder.append( record.uuid ); // the rows come oldest first
  }

  const QList<LegacyGroupRecord> groups = m_database.loadGroups();
  for( const LegacyGroupRecord& record : groups )
    m_groups.insert( record.uuid, record );

  m_addresses = m_database.loadAddresses();
  applyAddressRetention();

  qCDebug( lcNetwork ) << "LegacyDirectory loaded" << m_users.size() << "user(s)," << m_groups.size() << "group(s) and"
                       << m_addresses.size() << "address(es)";
  return true;
}

void LegacyDirectory::close()
{
  m_database.close();
}

bool LegacyDirectory::isPersistent() const
{
  return m_database.isOpen();
}

QUuid LegacyDirectory::userUuid( const QString& account_name, const QString& domain_name, const QString& user_hash )
{
  const QUuid from_hash = uuidFromHash( user_hash );
  if( !from_hash.isNull() )
    return from_hash;

  const QUuid from_account = LocalIdentity::deriveFromAccountAndDomain( account_name, domain_name );
  if( !from_account.isNull() )
    return from_account;

  const QString trimmed_hash = user_hash.trimmed();
  if( trimmed_hash.isEmpty() )
    return QUuid();

  return LocalIdentity::deriveFromString( c_userHashSeedPrefix + trimmed_hash );
}

QUuid LegacyDirectory::uuidFromHash( const QString& user_hash )
{
  // An old user hash is the hex SHA-256 the old
  // Settings::createLocalUserHash() makes: 64 hex digits, no dashes, so it
  // can never parse as a uuid. That is what makes this test unambiguous
  // without needing any marker of its own.
  const QUuid uuid = QUuid::fromString( user_hash );
  if( uuid.isNull() )
    return QUuid();

  // QUuid::fromString() also accepts a few looser spellings; only a form we
  // ourselves would have written counts.
  if( uuid.toString( QUuid::WithoutBraces ).compare( user_hash, Qt::CaseInsensitive ) == 0 )
    return uuid;

  // **Deliberately tolerant of the braced form**: an earlier bridge wrote
  // braces and this hash makes a round trip through storage we do not own --
  // we write it, an old peer keeps it in its beebeep.ini, another old peer
  // hands it back to us inside a group member record. **This guards against
  // nothing that exists today**: every environment that ever saw the braced
  // form is a test one and can be wiped. It is kept only because we are not
  // the ones who decide what comes back, and it costs one comparison.
  if( uuid.toString( QUuid::WithBraces ).compare( user_hash, Qt::CaseInsensitive ) == 0 )
    return uuid;

  return QUuid();
}

QString LegacyDirectory::placeholderNickname( const QUuid& user_uuid )
{
  return c_placeholderNicknamePrefix + user_uuid.toString( QUuid::Id128 ).left( c_placeholderHexDigits );
}

QUuid LegacyDirectory::noteUser( const LegacyUserRecord& record )
{
  QUuid user_uuid;
  if( const std::optional<LegacyUserRecord> merged = mergedUser( record, false, &user_uuid ) )
    storeUser( *merged );
  return user_uuid;
}

void LegacyDirectory::noteUsers( const QList<LegacyUserRecord>& records )
{
  QHash<QUuid, LegacyUserRecord> changed;
  QList<QUuid> forgotten;
  for( const LegacyUserRecord& record : records )
  {
    const std::optional<LegacyUserRecord> merged = mergedUser( record, false, nullptr );
    if( !merged )
      continue;
    changed.insert( merged->uuid, *merged );
    forgotten.append( remember( *merged ) );
  }
  for( const QUuid& user_uuid : std::as_const( forgotten ) )
    changed.remove( user_uuid );
  if( !forgotten.isEmpty() )
    qCDebug( lcNetwork ) << "LegacyDirectory forgets" << forgotten.size() << "user(s) only ever listed by other peers -- past the" << m_maxListedOnlyUsers << "it keeps";
  if( m_database.isOpen() && !m_database.saveUsers( changed.values(), forgotten ) )
    qCWarning( lcNetwork ) << "LegacyDirectory keeps" << changed.size() << "listed user(s) in memory only";
}

QUuid LegacyDirectory::noteHello( const LegacyUserRecord& record )
{
  QUuid user_uuid;
  if( const std::optional<LegacyUserRecord> merged = mergedUser( record, true, &user_uuid ) )
    storeUser( *merged );
  return user_uuid;
}

std::optional<LegacyUserRecord> LegacyDirectory::mergedUser( const LegacyUserRecord& record, bool first_hand, QUuid* user_uuid_out ) const
{
  const QUuid user_uuid = userUuid( record.accountName, record.domainName, record.userHash );
  if( user_uuid_out )
    *user_uuid_out = user_uuid;
  if( user_uuid.isNull() )
    return std::nullopt;

  const auto known = m_users.constFind( user_uuid );
  LegacyUserRecord merged = known != m_users.constEnd() ? known.value() : LegacyUserRecord();
  merged.uuid = user_uuid;
  // Listed only while nobody but other peers ever named it: its own HELLO ends that for good.
  merged.isListedOnly = first_hand ? false : ( known == m_users.constEnd() || known.value().isListedOnly );
  if( first_hand && merged.isNewGeneration && uuidFromHash( record.userHash ).isNull() )
  {
    merged.isNewGeneration = false;
    qCDebug( lcNetwork ) << "LegacyDirectory hears user" << qPrintable( user_uuid.toString( QUuid::WithoutBraces ) )
                         << "on a 5.x client again -- old generation since this HELLO";
  }

  auto replace_if_set = []( QString& target, const QString& value )
  {
    if( !value.trimmed().isEmpty() )
      target = value;
  };
  // A new-generation user's record from an old peer is an echo: see the header.
  const bool is_new_generation = merged.isNewGeneration || record.isNewGeneration || !uuidFromHash( record.userHash ).isNull();
  const QString made_up_nickname = placeholderNickname( user_uuid );
  const bool holds_no_real_account = merged.accountName.trimmed().isEmpty()
                                     || merged.accountName.compare( made_up_nickname, Qt::CaseInsensitive ) == 0;
  const bool echoes_the_placeholder_name = record.nickname == made_up_nickname && !merged.nickname.trimmed().isEmpty();
  if( !is_new_generation || !echoes_the_placeholder_name )
    replace_if_set( merged.nickname, record.nickname );
  if( !is_new_generation || holds_no_real_account )
    replace_if_set( merged.accountName, record.accountName );
  if( !is_new_generation || merged.domainName.trimmed().isEmpty() )
    replace_if_set( merged.domainName, record.domainName );
  replace_if_set( merged.userHash, record.userHash );
  if( is_new_generation )
    merged.isNewGeneration = true;
  if( record.lastSeenAt.isValid() && ( !merged.lastSeenAt.isValid() || record.lastSeenAt > merged.lastSeenAt ) )
    merged.lastSeenAt = record.lastSeenAt;

  if( known != m_users.constEnd() && known.value() == merged )
    return std::nullopt;
  return merged;
}

void LegacyDirectory::noteNativePeer( const QUuid& user_uuid )
{
  if( user_uuid.isNull() )
    return;

  const auto known = m_users.constFind( user_uuid );
  if( known != m_users.constEnd() && known.value().isNewGeneration )
    return;

  LegacyUserRecord record = known != m_users.constEnd() ? known.value() : LegacyUserRecord();
  record.uuid = user_uuid;
  record.isNewGeneration = true;
  record.isListedOnly = false;
  storeUser( record );
}

void LegacyDirectory::noteNativeAccount( const QUuid& user_uuid, const QString& account_name, const QString& domain_name )
{
  if( user_uuid.isNull() || account_name.trimmed().isEmpty() )
    return;

  const auto known = m_users.constFind( user_uuid );
  LegacyUserRecord record = known != m_users.constEnd() ? known.value() : LegacyUserRecord();
  record.uuid = user_uuid;
  record.isNewGeneration = true;
  record.accountName = account_name;
  record.domainName = domain_name;
  record.isListedOnly = false;
  if( known != m_users.constEnd() && known.value() == record )
    return;

  storeUser( record );
  qCDebug( lcNetwork ) << "LegacyDirectory learned the OS account of native peer" << qPrintable( user_uuid.toString( QUuid::WithoutBraces ) );
}

std::optional<LegacyUserRecord> LegacyDirectory::user( const QUuid& user_uuid ) const
{
  const auto known = m_users.constFind( user_uuid );
  if( known == m_users.constEnd() )
    return std::nullopt;
  return known.value();
}

QList<QUuid> LegacyDirectory::oldGenerationPeerUuids() const
{
  QSet<QUuid> with_address;
  for( const KnownAddress& address : m_addresses )
    with_address.insert( address.userUuid );

  QList<QUuid> uuids;
  for( const LegacyUserRecord& record : m_users )
  {
    const bool met_as_old = record.lastSeenAt.isValid() || with_address.contains( record.uuid );
    if( met_as_old && !record.isNewGeneration )
      uuids.append( record.uuid );
  }
  for( const QUuid& user_uuid : std::as_const( with_address ) )
  {
    if( !user_uuid.isNull() && !m_users.contains( user_uuid ) )
      uuids.append( user_uuid ); // an address with no record: nothing says the user is new-generation
  }
  return uuids;
}

bool LegacyDirectory::hasMetOldGeneration() const
{
  if( !m_addresses.isEmpty() )
    return true;
  return std::ranges::any_of( m_users, []( const LegacyUserRecord& record )
  {
    return record.lastSeenAt.isValid() && uuidFromHash( record.userHash ).isNull();
  } );
}

std::optional<LegacyUserRecord> LegacyDirectory::memberRecordFor( const QUuid& user_uuid ) const
{
  std::optional<LegacyUserRecord> record = user( user_uuid );
  if( !record.has_value() )
    return std::nullopt;

  if( !record->isNewGeneration )
    return record;

  if( record->nickname.trimmed().isEmpty() )
    record->nickname = placeholderNickname( user_uuid );
  if( record->accountName.trimmed().isEmpty() || record->userHash.trimmed().isEmpty() )
    record->userHash = user_uuid.toString( QUuid::WithoutBraces );
  return record;
}

QUuid LegacyDirectory::groupUuidCandidate( const QString& private_id )
{
  if( private_id.trimmed().isEmpty() )
    return QUuid();

  const QUuid from_id = uuidFromHash( private_id );
  return from_id.isNull() ? LocalIdentity::deriveFromString( c_groupSeedPrefix + private_id ) : from_id;
}

QUuid LegacyDirectory::knownGroupUuidForPrivateId( const QString& private_id ) const
{
  const QUuid group_uuid = groupUuidCandidate( private_id );
  if( group_uuid.isNull() || privateIdForGroup( group_uuid ) != private_id )
    return QUuid();
  return group_uuid;
}

QUuid LegacyDirectory::groupUuidForPrivateId( const QString& private_id )
{
  const QUuid group_uuid = groupUuidCandidate( private_id );
  if( group_uuid.isNull() )
    return QUuid();

  if( privateIdForGroup( group_uuid ) == private_id )
    return group_uuid;

  const auto known = m_groups.constFind( group_uuid );
  LegacyGroupRecord record;
  record.uuid = group_uuid;
  record.privateId = private_id;
  record.hasLeft = known != m_groups.constEnd() && known.value().hasLeft;
  storeGroup( record );
  return group_uuid;
}

std::optional<QString> LegacyDirectory::privateIdForGroup( const QUuid& group_uuid ) const
{
  const auto known = m_groups.constFind( group_uuid );
  if( known != m_groups.constEnd() )
    return known.value().privateId;

  if( group_uuid.version() == QUuid::Random )
    return group_uuid.toString( QUuid::WithoutBraces );

  return std::nullopt;
}

bool LegacyDirectory::setGroupLeft( const QUuid& group_uuid, bool has_left )
{
  const std::optional<QString> private_id = privateIdForGroup( group_uuid );
  if( !private_id.has_value() )
  {
    qCDebug( lcNetwork ) << "LegacyDirectory has no old id for group" << qPrintable( group_uuid.toString( QUuid::WithoutBraces ) ) << "-- cannot mark it left";
    return false;
  }

  if( isGroupLeft( group_uuid ) == has_left )
    return true;

  LegacyGroupRecord record;
  record.uuid = group_uuid;
  record.privateId = private_id.value();
  record.hasLeft = has_left;
  storeGroup( record );
  return true;
}

bool LegacyDirectory::isGroupLeft( const QUuid& group_uuid ) const
{
  const auto known = m_groups.constFind( group_uuid );
  return known != m_groups.constEnd() && known.value().hasLeft;
}

void LegacyDirectory::noteAddress( const KnownAddress& address )
{
  if( address.userUuid.isNull() || !address.networkAddress.isHostAddressValid() || !address.networkAddress.isHostPortValid() )
    return;

  m_addresses.removeIf( [ &address ]( const KnownAddress& known )
  {
    return known.userUuid == address.userUuid && known.networkAddress == address.networkAddress;
  } );
  m_addresses.append( address );

  if( m_database.isOpen() && !m_database.saveAddress( address ) )
    qCWarning( lcNetwork ) << "LegacyDirectory keeps address" << qPrintable( address.networkAddress.toString() ) << "in memory only";
}

void LegacyDirectory::setAddressRetention( const KnownAddressRetention& retention, const QDateTime& now )
{
  m_addressRetention = retention;
  m_addressRetentionNow = now;
}

void LegacyDirectory::forgetAddress( const NetworkAddress& network_address )
{
  const qsizetype removed = m_addresses.removeIf( [ &network_address ]( const KnownAddress& known ) { return known.networkAddress == network_address; } );
  if( removed == 0 )
    return;

  qCDebug( lcNetwork ) << "LegacyDirectory forgets legacy address" << qPrintable( network_address.toString() );
  if( m_database.isOpen() && !m_database.removeAddress( network_address ) )
    qCWarning( lcNetwork ) << "LegacyDirectory could not remove address" << qPrintable( network_address.toString() ) << "from the database";
}

void LegacyDirectory::importRecords( const QList<LegacyUserRecord>& users, const QList<LegacyGroupRecord>& groups, const QList<KnownAddress>& addresses )
{
  for( const LegacyUserRecord& user : users )
    noteUser( user );

  for( const LegacyGroupRecord& group : groups )
  {
    const QUuid group_uuid = groupUuidForPrivateId( group.privateId );
    if( !group_uuid.isNull() && group.hasLeft )
      setGroupLeft( group_uuid, true );
  }

  for( const KnownAddress& address : addresses )
    noteAddress( address );

  applyAddressRetention();

  qCDebug( lcNetwork ) << "LegacyDirectory imported" << users.size() << "user(s)," << groups.size() << "group(s) and" << addresses.size() << "address(es)";
}

void LegacyDirectory::applyAddressRetention()
{
  if( !m_addressRetention.has_value() || m_addresses.isEmpty() )
    return;

  const KnownAddressRetention::Verdict verdict = m_addressRetention->judge( m_addresses, m_addressRetentionNow );
  m_addresses = verdict.kept;
  if( verdict.removed.isEmpty() && verdict.changed.isEmpty() )
    return;

  if( m_database.isOpen() )
  {
    for( const KnownAddress& row : verdict.changed )
    {
      if( !m_database.saveAddress( row ) )
        qCWarning( lcNetwork ) << "LegacyDirectory could not write back address" << qPrintable( row.networkAddress.toString() );
    }

    for( const KnownAddress& row : verdict.removed )
    {
      if( !m_database.removeAddress( row.networkAddress ) )
        qCWarning( lcNetwork ) << "LegacyDirectory could not remove address" << qPrintable( row.networkAddress.toString() ) << "from the database";
    }

    // The file deletes by address, whichever peer the row was saved for: a
    // kept row of another peer at the same address is written again.
    for( const KnownAddress& row : verdict.removed )
    {
      for( const KnownAddress& kept : std::as_const( m_addresses ) )
      {
        if( kept.networkAddress == row.networkAddress && !m_database.saveAddress( kept ) )
          qCWarning( lcNetwork ) << "LegacyDirectory could not restore address" << qPrintable( kept.networkAddress.toString() );
      }
    }
  }

  qCDebug( lcNetwork ) << "LegacyDirectory forgot" << verdict.removed.size() << "older address(es) by the retention";
}

void LegacyDirectory::storeUser( const LegacyUserRecord& record )
{
  const QList<QUuid> forgotten = remember( record );
  if( !m_database.isOpen() )
    return;
  if( forgotten.contains( record.uuid ) ? !m_database.saveUsers( {}, forgotten ) : !m_database.saveUsers( { record }, forgotten ) )
    qCWarning( lcNetwork ) << "LegacyDirectory keeps user" << qPrintable( record.uuid.toString( QUuid::WithoutBraces ) ) << "in memory only";
}

QList<QUuid> LegacyDirectory::remember( const LegacyUserRecord& record )
{
  const auto known = m_users.constFind( record.uuid );
  const bool was_listed_only = known != m_users.constEnd() && known.value().isListedOnly;
  m_users.insert( record.uuid, record );
  if( was_listed_only && !record.isListedOnly )
    m_listedOnlyOrder.removeOne( record.uuid );
  else if( !was_listed_only && record.isListedOnly )
    m_listedOnlyOrder.append( record.uuid );

  QList<QUuid> forgotten;
  while( m_listedOnlyOrder.size() > m_maxListedOnlyUsers )
  {
    const QUuid oldest = m_listedOnlyOrder.takeFirst();
    m_users.remove( oldest );
    forgotten.append( oldest );
  }
  return forgotten;
}

void LegacyDirectory::storeGroup( const LegacyGroupRecord& record )
{
  m_groups.insert( record.uuid, record );
  if( m_database.isOpen() && !m_database.saveGroup( record ) )
    qCWarning( lcNetwork ) << "LegacyDirectory keeps group" << qPrintable( record.uuid.toString( QUuid::WithoutBraces ) ) << "in memory only";
}
