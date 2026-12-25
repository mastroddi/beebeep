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
#include "TextRules.h"

#include <QSet>

#include <algorithm>

namespace
{

/** Seed prefix of a group born on the old side; never change it. */
constexpr QLatin1StringView c_groupSeedPrefix( "legacy-group:" );

constexpr QLatin1StringView c_placeholderNicknamePrefix( "BeeBEEP " );

constexpr int c_placeholderHexDigits = 8;

/** The shared accounts kept, at most. **At it every account is taken for shared**: one left out would be trusted to name a single person. */
constexpr qsizetype c_maxSharedAccounts = 4096;

/** The hashes a row remembers of before a reinstall, at most: the newest stay. */
constexpr qsizetype c_maxEarlierHashes = 8;

/** @brief The hash of the 5.x installation record stands for: the one it is bound to, else the one it was given; empty for a new-generation uuid. */
QString installationHashOf( const LegacyUserRecord& record )
{
  if( !record.boundHash.isEmpty() || record.isNewGeneration )
    return record.boundHash; // a native peer's old hash only describes it to a 5.x: whoever presents it is not that peer
  return LegacyDirectory::uuidFromHash( record.userHash ).isNull() ? record.userHash.trimmed() : QString();
}

/** @brief Whether record's nickname is only its account's name: 5.x proposes that to everyone, so it tells nobody apart. */
bool isNicknameOfAccount( const LegacyUserRecord& record )
{
  return TextRules::cleanName( record.nickname ).compare( record.accountName.trimmed(), Qt::CaseInsensitive ) == 0;
}

/** @brief Whether two nicknames are one name as it is shown, a peer's own word cleaned as any name from the wire. */
bool isSameName( const QString& name, const QString& other )
{
  const QString cleaned = TextRules::cleanName( name );
  return !cleaned.isEmpty() && cleaned == TextRules::cleanName( other );
}

} // anonymous namespace


bool LegacyDirectory::open( const QString& db_path, const QByteArray& password )
{
  m_users.clear();
  m_usersByHash.clear();
  m_claims.clear();
  m_sharedAccounts.clear();
  m_leftToNobody.clear();
  m_listedOnlyOrder.clear();
  m_groups.clear();
  m_addresses.clear();

  m_isFileLost = !m_database.open( db_path, password );
  if( m_isFileLost )
  {
    qCWarning( lcNetwork ) << "LegacyDirectory could not open" << qPrintable( LogText::ownPath( db_path ) ) << "-- running in memory only, what earlier runs learned is unavailable";
    return false;
  }

  QSet<QUuid> earlier_rows;
  const QList<LegacyUserRecord> users = m_database.loadUsers( &earlier_rows );
  for( const LegacyUserRecord& record : users )
  {
    m_users.insert( record.uuid, record );
    if( const QString hash = installationHashOf( record ); !hash.isEmpty() )
      m_usersByHash.insert( hash, record.uuid );
    if( record.isListedOnly )
      m_listedOnlyOrder.append( record.uuid ); // the rows come oldest first
  }
  const std::optional<QSet<QUuid>> shared = m_database.loadSharedAccounts();
  m_isSharedListRead = shared.has_value();
  m_sharedAccounts = shared.value_or( QSet<QUuid>() );
  for( const LegacyUserRecord& record : users )
  {
    // The rows say it too: somebody known by the installation is there because another has the account.
    const QUuid account_uuid = LocalIdentity::deriveFromAccountAndDomain( record.accountName, record.domainName );
    if( !record.boundHash.isEmpty() && !account_uuid.isNull() && record.uuid == installationUuid( record.boundHash ) )
      addSharedAccount( account_uuid );
  }
  // Not dealt with for sure by the run that found them, which did not close.
  const std::optional<QSet<QUuid>> left_to_nobody = m_database.loadLeftToNobody();
  m_isLeftToNobodyRead = left_to_nobody.has_value();
  for( const LegacyUserRecord& record : users )
  {
    // The list not readable, the rows say it: one of a 5.x user with no hash at all is what such a row is.
    const bool is_left = left_to_nobody ? left_to_nobody->contains( record.uuid ) : record.userHash.trimmed().isEmpty() && !record.isListedOnly;
    if( is_left && record.boundHash.isEmpty() && !record.isNewGeneration )
      m_leftToNobody.append( record.uuid );
  }
  if( !earlier_rows.isEmpty() )
    bindEarlierRows( earlier_rows );

  const QList<LegacyGroupRecord> groups = m_database.loadGroups();
  for( const LegacyGroupRecord& record : groups )
    m_groups.insert( record.uuid, record );
  tellSharedAccounts();

  m_addresses = m_database.loadAddresses();
  applyAddressRetention();

  qCDebug( lcNetwork ) << "LegacyDirectory loaded" << m_users.size() << "user(s)," << m_groups.size() << "group(s) and"
                       << m_addresses.size() << "address(es)";
  return true;
}

void LegacyDirectory::close()
{
  LegacyDatabase::UuidLists lists;
  lists.leftToNobody = QSet<QUuid>();
  if( m_database.isOpen() && m_isLeftToNobodyRead && !m_leftToNobody.isEmpty() && !m_database.saveUsers( {}, {}, lists ) )
    qCWarning( lcNetwork ) << "LegacyDirectory could not write that the rows left to nobody were dealt with -- told again at the next start";
  m_database.close();
}

bool LegacyDirectory::isPersistent() const
{
  return m_database.isOpen();
}

void LegacyDirectory::setLocalUser( const QUuid& local_uuid, const QString& nickname, const QString& own_user_hash )
{
  m_localUuid = local_uuid;
  m_localNickname = nickname;
  m_ownUserHash = own_user_hash.trimmed();
}

void LegacyDirectory::setSavedUserNames( const QHash<QUuid, QString>& names )
{
  m_savedUserNames = names;
}

void LegacyDirectory::noteUserName( const QUuid& user_uuid, const QString& name )
{
  if( !user_uuid.isNull() && !name.trimmed().isEmpty() )
    m_savedUserNames.insert( user_uuid, name );
}

bool LegacyDirectory::isNameOfRow( const LegacyUserRecord& row, const QString& nickname ) const
{
  return isSameName( row.nickname, nickname ) || isSameName( m_savedUserNames.value( row.uuid ), nickname );
}

void LegacyDirectory::setOnlineProbe( const std::function<bool( const QUuid& )>& is_online )
{
  m_isOnline = is_online;
}

void LegacyDirectory::setSharedAccountsListener( const std::function<void( const QList<QUuid>& )>& listener )
{
  m_sharedAccountsListener = listener;
}

QUuid LegacyDirectory::installationUuid( const QString& user_hash )
{
  return LocalIdentity::deriveFromLegacyHash( user_hash );
}

QUuid LegacyDirectory::userUuid( const QString& account_name, const QString& domain_name, const QString& user_hash ) const
{
  LegacyUserRecord record;
  record.accountName = account_name;
  record.domainName = domain_name;
  record.userHash = user_hash;
  return userUuid( record );
}

QUuid LegacyDirectory::userUuid( const LegacyUserRecord& hello ) const
{
  return resolvedUuid( hello, Source::Hello, {} );
}

LegacyUserRecord LegacyDirectory::recordOf( const LegacyHello& hello )
{
  LegacyUserRecord record;
  record.nickname = hello.nickname;
  record.accountName = hello.accountName;
  record.domainName = hello.domainName;
  record.userHash = hello.userHash;
  record.hostName = hello.hostName;
  return record;
}

QUuid LegacyDirectory::claimUserUuid( const LegacyUserRecord& hello )
{
  const QUuid user_uuid = userUuid( hello );
  const QString hash = hello.userHash.trimmed();
  if( !user_uuid.isNull() && !hash.isEmpty() && user_uuid != m_localUuid )
    m_claims.insert( hash, user_uuid );
  return user_uuid;
}

void LegacyDirectory::releaseClaim( const QUuid& user_uuid )
{
  m_claims.removeIf( [ &user_uuid ]( const std::pair<const QString&, QUuid&>& claim ) { return claim.second == user_uuid; } );
}

bool LegacyDirectory::isClaimedByAnother( const QUuid& user_uuid, const QString& hash ) const
{
  for( auto it = m_claims.cbegin(); it != m_claims.cend(); ++it )
  {
    if( it.value() == user_uuid && it.key() != hash )
      return true;
  }
  return false;
}

QUuid LegacyDirectory::resolvedUuid( const LegacyUserRecord& record, Source source, const QSet<QUuid>& split_accounts ) const
{
  const QUuid from_hash = uuidFromHash( record.userHash );
  if( !from_hash.isNull() )
    return from_hash;

  const QString hash = record.userHash.trimmed();
  const QUuid account_uuid = LocalIdentity::deriveFromAccountAndDomain( record.accountName, record.domainName );

  // Ourselves: our own 5.x, not whoever has our account.
  if( !m_localUuid.isNull() )
  {
    if( installationUuid( hash ) == m_localUuid )
      return m_localUuid;
    if( account_uuid == m_localUuid )
    {
      const bool is_own_name_listed = source != Source::Hello && m_ownUserHash.isEmpty() && isSameName( m_localNickname, record.nickname );
      if( hash.isEmpty() || hash == m_ownUserHash || is_own_name_listed )
        return m_localUuid;
    }
  }

  // The installation, already known: whatever account or name it presents now.
  if( !hash.isEmpty() )
  {
    if( const auto claim = m_claims.constFind( hash ); claim != m_claims.constEnd() )
      return claim.value();
    QUuid known_uuid;
    QDateTime known_seen_at;
    for( auto it = m_usersByHash.constFind( hash ); it != m_usersByHash.constEnd() && it.key() == hash; ++it )
    {
      if( it.value() == account_uuid )
        return account_uuid;
      const QDateTime seen_at = m_users.value( it.value() ).lastSeenAt;
      if( known_uuid.isNull() || ( seen_at.isValid() && ( !known_seen_at.isValid() || seen_at > known_seen_at ) ) )
      {
        known_uuid = it.value();
        known_seen_at = seen_at;
      }
    }
    if( !known_uuid.isNull() )
      return known_uuid;
  }
  if( account_uuid.isNull() )
    return installationUuid( hash );

  const auto account_row = m_users.constFind( account_uuid );
  const bool has_account_row = account_row != m_users.constEnd();
  if( hash.isEmpty() ) // no 5.x sends an empty one: it never takes the place of a known installation
    return source == Source::Hello && has_account_row && !account_row->boundHash.isEmpty() ? QUuid() : account_uuid;

  const bool is_shared = account_uuid == m_localUuid || isAccountShared( account_uuid ) || split_accounts.contains( account_uuid );
  if( has_account_row )
  {
    // **Never back to the row**: a hash is no secret, and whoever has the row now keeps it. One heard again was no reinstall: a user of its own.
    if( source == Source::Hello && account_row->earlierHashes.contains( hash ) )
      return installationUuid( hash );
    // **The account's own name is no evidence**: 5.x proposes it as the nickname, so where the account is shared the name is too.
    // It says who somebody is only against a row that holds no hash at all.
    const bool is_same_name = isNameOfRow( *account_row, record.nickname )
                              && ( installationHashOf( *account_row ).isEmpty() || !isNicknameOfAccount( record ) );
    switch( source )
    {
    case Source::Hello:
      // A row no installation has yet: it belongs to whoever the name it shows is.
      // One only listed by others is nobody's either: a list, true or false, never costs somebody the uuid of an account that is theirs alone.
      if( ( is_same_name || ( account_row->isListedOnly && !is_shared ) ) && !account_row->isNewGeneration && account_row->boundHash.isEmpty()
          && !isClaimedByAnother( account_uuid, hash ) )
        return account_uuid;
      if( !is_shared && isReinstalled( record, *account_row ) )
        return account_uuid;
      break;
    case Source::MemberList:
      if( is_same_name && !is_shared )
        return account_uuid; // the listed hash may be an old one
      break;
    case Source::Import:
      if( is_same_name && installationHashOf( *account_row ).isEmpty() )
        return account_uuid;
      break;
    }
  }
  if( !has_account_row && !is_shared && !isClaimedByAnother( account_uuid, hash ) )
  {
    // Known to the application but not here (this file was lost): only for whoever the name is.
    const auto saved_name = m_savedUserNames.constFind( account_uuid );
    if( saved_name == m_savedUserNames.constEnd() || isSameName( saved_name.value(), record.nickname ) )
      return account_uuid;
  }

  return installationUuid( hash ); // somebody else has the account's row: this one is known by its installation
}

bool LegacyDirectory::isReinstalled( const LegacyUserRecord& hello, const LegacyUserRecord& account_row ) const
{
  const QString host_name = hello.hostName.trimmed();
  return !host_name.isEmpty() && !TextRules::cleanName( hello.nickname ).isEmpty() && !account_row.boundHash.isEmpty() && !account_row.isNewGeneration
         && account_row.hostName.trimmed().compare( host_name, Qt::CaseInsensitive ) == 0 && isNameOfRow( account_row, hello.nickname )
         && !( m_isOnline && m_isOnline( account_row.uuid ) ) && !isClaimedByAnother( account_row.uuid, hello.userHash.trimmed() );
}

QSet<QUuid> LegacyDirectory::accountsOfSeveralInstallations( const QList<LegacyUserRecord>& records )
{
  QHash<QUuid, QString> first_hashes;
  QSet<QUuid> several;
  for( const LegacyUserRecord& record : records )
  {
    const QString hash = record.userHash.trimmed();
    const QUuid account_uuid = LocalIdentity::deriveFromAccountAndDomain( record.accountName, record.domainName );
    if( hash.isEmpty() || account_uuid.isNull() || !uuidFromHash( hash ).isNull() )
      continue;
    const auto first = first_hashes.constFind( account_uuid );
    if( first == first_hashes.constEnd() )
      first_hashes.insert( account_uuid, hash );
    else if( first.value() != hash )
      several.insert( account_uuid );
  }
  return several;
}

QList<QUuid> LegacyDirectory::listedUserUuids( const QList<LegacyUserRecord>& records ) const
{
  const QSet<QUuid> split_accounts = accountsOfSeveralInstallations( records );
  QList<QUuid> uuids;
  uuids.reserve( records.size() );
  for( const LegacyUserRecord& record : records )
    uuids.append( resolvedUuid( record, Source::MemberList, split_accounts ) );
  return uuids;
}

bool LegacyDirectory::isAccountShared( const QUuid& account_uuid ) const
{
  return m_sharedAccounts.size() >= c_maxSharedAccounts || m_sharedAccounts.contains( account_uuid );
}

void LegacyDirectory::addSharedAccount( const QUuid& account_uuid )
{
  if( m_sharedAccounts.size() >= c_maxSharedAccounts )
    return;
  m_sharedAccounts.insert( account_uuid );
  if( m_sharedAccounts.size() == c_maxSharedAccounts )
    qCWarning( lcNetwork ) << "LegacyDirectory knows" << c_maxSharedAccounts << "shared accounts, all it keeps -- every account is taken for shared from now on";
}

void LegacyDirectory::tellSharedAccounts() const
{
  if( !m_sharedAccountsListener || m_sharedAccounts.isEmpty() )
    return;
  QList<QUuid> accounts = m_sharedAccounts.values();
  if( m_sharedAccounts.size() >= c_maxSharedAccounts )
    accounts.append( QUuid() );
  m_sharedAccountsListener( accounts );
}

void LegacyDirectory::noteSharedAccounts( const QSet<QUuid>& accounts )
{
  const qsizetype known = m_sharedAccounts.size();
  for( const QUuid& account_uuid : accounts )
    addSharedAccount( account_uuid );
  if( m_sharedAccounts.size() == known )
    return;
  tellSharedAccounts();
  qCDebug( lcNetwork ) << "LegacyDirectory knows" << m_sharedAccounts.size() << "account(s) more than one 5.x installation uses -- each person there is known by the installation";
  if( !m_database.isOpen() || !m_isSharedListRead )
    return; // a list that could not be read is never written over
  LegacyDatabase::UuidLists lists;
  lists.sharedAccounts = m_sharedAccounts;
  if( !m_database.saveUsers( {}, {}, lists ) )
    qCWarning( lcNetwork ) << "LegacyDirectory keeps the shared accounts in memory only";
}

void LegacyDirectory::noteSharedIfSplit( const LegacyUserRecord& record, const QUuid& user_uuid )
{
  const QUuid account_uuid = LocalIdentity::deriveFromAccountAndDomain( record.accountName, record.domainName );
  if( !account_uuid.isNull() && user_uuid != account_uuid && user_uuid == installationUuid( record.userHash ) )
    noteSharedAccounts( { account_uuid } );
}

void LegacyDirectory::bindEarlierRows( const QSet<QUuid>& earlier_rows )
{
  QList<LegacyUserRecord> changed;
  for( const QUuid& user_uuid : earlier_rows )
  {
    LegacyUserRecord bound = m_users.value( user_uuid );
    const auto saved_name = m_savedUserNames.constFind( user_uuid );
    const bool is_saved = saved_name != m_savedUserNames.constEnd();
    const QString hash = installationHashOf( bound ); // none for a native peer: a 5.x of its account is somebody else
    if( !hash.isEmpty() && is_saved && !isSameName( bound.nickname, saved_name.value() ) )
    {
      // The hash is another person's than the name shown: nobody has the row until that name comes back.
      if( const QUuid account_uuid = LocalIdentity::deriveFromAccountAndDomain( bound.accountName, bound.domainName );
          !account_uuid.isNull() )
        addSharedAccount( account_uuid );
      bound.nickname = saved_name.value();
      bound.userHash.clear();
      if( !m_leftToNobody.contains( user_uuid ) )
        m_leftToNobody.append( user_uuid );
    }
    else if( !hash.isEmpty() && !bound.isListedOnly && ( is_saved || bound.lastSeenAt.isValid() ) )
    {
      bound.boundHash = hash; // of a HELLO: a list's can be an old one, and the HELLO of that name brings its own
    }
    changed.append( bound ); // unchanged too: written by this version from now on
  }

  for( const LegacyUserRecord& record : std::as_const( changed ) )
    remember( record );
  // **One write**: a row bound without the rest would be taken for one already dealt with.
  LegacyDatabase::UuidLists lists;
  if( m_isSharedListRead )
    lists.sharedAccounts = m_sharedAccounts;
  if( m_isLeftToNobodyRead )
    lists.leftToNobody = QSet<QUuid>( m_leftToNobody.cbegin(), m_leftToNobody.cend() );
  if( !m_database.saveUsers( changed, {}, lists ) )
    qCWarning( lcNetwork ) << "LegacyDirectory could not write which installation each row stands for -- done again at the next start";
  qCInfo( lcNetwork ) << "LegacyDirectory bound the rows of an earlier version to the installations they stand for:" << changed.size() << "of" << m_users.size()
                      << "row(s)," << m_leftToNobody.size() << "left to nobody";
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
  const QUuid user_uuid = resolvedUuid( record, Source::MemberList, {} );
  if( const std::optional<LegacyUserRecord> merged = mergedUser( record, Source::MemberList, user_uuid ) )
    storeUser( *merged );
  return user_uuid;
}

QList<QUuid> LegacyDirectory::noteUsers( const QList<LegacyUserRecord>& records )
{
  return learnUsers( records, Source::MemberList );
}

QList<QUuid> LegacyDirectory::importUsers( const QList<LegacyUserRecord>& records )
{
  return learnUsers( records, Source::Import );
}

QList<QUuid> LegacyDirectory::learnUsers( const QList<LegacyUserRecord>& records, Source source )
{
  const QSet<QUuid> split_accounts = accountsOfSeveralInstallations( records );
  if( source == Source::Import )
    noteSharedAccounts( split_accounts );

  QList<QUuid> uuids;
  QHash<QUuid, LegacyUserRecord> changed;
  QList<QUuid> forgotten;
  for( const LegacyUserRecord& record : records )
  {
    const QUuid user_uuid = record.uuid.isNull() ? resolvedUuid( record, source, split_accounts ) : record.uuid;
    uuids.append( user_uuid );
    if( user_uuid == m_localUuid )
      continue; // ourselves: no row of our own here
    const std::optional<LegacyUserRecord> merged = mergedUser( record, source, user_uuid );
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
  return uuids;
}

QUuid LegacyDirectory::noteHello( const LegacyUserRecord& record )
{
  const QUuid user_uuid = userUuid( record );
  if( user_uuid.isNull() || user_uuid == m_localUuid )
    return user_uuid;
  m_claims.remove( record.userHash.trimmed() ); // the row says it from now on
  std::optional<LegacyUserRecord> merged = mergedUser( record, Source::Hello, user_uuid );
  const LegacyUserRecord known = m_users.value( user_uuid );
  if( merged && !known.boundHash.isEmpty() && !merged->boundHash.isEmpty() && merged->boundHash != known.boundHash )
  {
    merged->earlierHashes.append( known.boundHash );
    if( merged->earlierHashes.size() > c_maxEarlierHashes )
      merged->earlierHashes.removeFirst();
  }
  if( merged )
    storeUser( *merged );
  noteSharedIfSplit( record, user_uuid );
  return user_uuid;
}

std::optional<LegacyUserRecord> LegacyDirectory::mergedUser( const LegacyUserRecord& record, Source source, const QUuid& user_uuid ) const
{
  if( user_uuid.isNull() )
    return std::nullopt;

  const bool first_hand = source == Source::Hello;
  const QString hash = uuidFromHash( record.userHash ).isNull() ? record.userHash.trimmed() : QString();
  const auto known = m_users.constFind( user_uuid );
  // Someone else's word never moves a row to another installation, nor describes it by that one's fields.
  if( !first_hand && known != m_users.constEnd() && !known->boundHash.isEmpty() && !hash.isEmpty() && known->boundHash != hash )
    return std::nullopt;

  LegacyUserRecord merged = known != m_users.constEnd() ? known.value() : LegacyUserRecord();
  merged.uuid = user_uuid;
  // Listed only while nobody but other peers ever named it: its own HELLO ends that for good.
  merged.isListedOnly = first_hand || source == Source::Import ? false : ( known == m_users.constEnd() || known.value().isListedOnly );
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
  if( source != Source::MemberList && !hash.isEmpty() )
    merged.boundHash = hash;
  if( first_hand )
    replace_if_set( merged.hostName, record.hostName );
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
  if( known != m_users.constEnd() && ( known.value().isNewGeneration || !known.value().boundHash.isEmpty() ) )
    return; // a 5.x installation's row: only partInstallation() makes it a native peer's

  LegacyUserRecord record = known != m_users.constEnd() ? known.value() : LegacyUserRecord();
  record.uuid = user_uuid;
  record.isNewGeneration = true;
  record.isListedOnly = false;
  storeUser( record );
}

void LegacyDirectory::partInstallation( const QUuid& user_uuid )
{
  noteNativePeer( user_uuid );
  LegacyUserRecord record = m_users.value( user_uuid );
  if( record.boundHash.isEmpty() )
    return;

  qCDebug( lcNetwork ) << "LegacyDirectory parts native user" << qPrintable( user_uuid.toString( QUuid::WithoutBraces ) )
                       << "from the 5.x installation its row stood for -- whoever presents it has a row of its own";
  record.isNewGeneration = true;
  record.isListedOnly = false;
  record.boundHash.clear();
  record.earlierHashes.clear();
  storeUser( record );
}

bool LegacyDirectory::isAnotherInstallation( const LegacyUserRecord& hello, const QUuid& user_uuid ) const
{
  const auto row = m_users.constFind( user_uuid );
  if( row == m_users.constEnd() )
    return m_isFileLost && m_savedUserNames.contains( user_uuid ); // whose row it was is written where we cannot read
  if( row->isNewGeneration )
    return false;
  const QString hash = hello.userHash.trimmed();
  if( !row->boundHash.isEmpty() )
    return row->boundHash != hash;
  return row->isListedOnly && !row->userHash.trimmed().isEmpty() && row->userHash.trimmed() != hash
         && ( !isNameOfRow( *row, hello.nickname ) || isNicknameOfAccount( hello ) );
}

void LegacyDirectory::noteNativeAccount( const QUuid& user_uuid, const QString& account_name, const QString& domain_name )
{
  if( user_uuid.isNull() || account_name.trimmed().isEmpty() )
    return;

  const auto known = m_users.constFind( user_uuid );
  LegacyUserRecord record = known != m_users.constEnd() ? known.value() : LegacyUserRecord();
  if( !record.boundHash.isEmpty() )
    return; // still a 5.x installation's row (noteNativePeer()): it is told again at the next connection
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

QUuid LegacyDirectory::otherRowOfInstallation( const QUuid& native_uuid ) const
{
  for( const LegacyUserRecord& row : m_users )
  {
    if( !row.boundHash.isEmpty() && row.uuid != native_uuid && installationUuid( row.boundHash ) == native_uuid )
      return row.uuid;
  }
  return QUuid();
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

  LegacyGroupRecord record = m_groups.value( group_uuid );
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

void LegacyDirectory::importRecords( const QList<LegacyGroupRecord>& groups, const QList<KnownAddress>& addresses )
{
  for( const LegacyGroupRecord& group : groups )
  {
    const QUuid group_uuid = groupUuidForPrivateId( group.privateId );
    if( !group_uuid.isNull() && group.hasLeft )
      setGroupLeft( group_uuid, true );
  }

  for( const KnownAddress& address : addresses )
    noteAddress( address );

  applyAddressRetention();

  qCDebug( lcNetwork ) << "LegacyDirectory imported" << groups.size() << "group(s) and" << addresses.size() << "address(es)";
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
  const QString old_hash = known != m_users.constEnd() ? installationHashOf( known.value() ) : QString();
  const QString new_hash = installationHashOf( record );
  if( old_hash != new_hash )
  {
    if( !old_hash.isEmpty() )
      m_usersByHash.remove( old_hash, record.uuid );
    if( !new_hash.isEmpty() )
      m_usersByHash.insert( new_hash, record.uuid );
  }
  m_users.insert( record.uuid, record );
  if( was_listed_only && !record.isListedOnly )
    m_listedOnlyOrder.removeOne( record.uuid );
  else if( !was_listed_only && record.isListedOnly )
    m_listedOnlyOrder.append( record.uuid );

  QList<QUuid> forgotten;
  while( m_listedOnlyOrder.size() > m_maxListedOnlyUsers )
  {
    const QUuid oldest = m_listedOnlyOrder.takeFirst();
    m_usersByHash.remove( installationHashOf( m_users.value( oldest ) ), oldest );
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
