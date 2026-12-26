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

#include "RcPolicy.h"
#include "BeepSoundNames.h"
#include "CircleRefusalWords.h"
#include "DataFolderPath.h"
#include "ExecutableFolder.h"
#include "LogText.h"
#include "PluginManifestFile.h"
#include "RcFile.h"
#include "RcKeys.h"

#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QUrl>

#include <algorithm>

namespace RcPolicy
{

QString dataFolderOverride( const QString& rc_file_path, QString* error, const std::function<QString()>& detect_account_name )
{
  Q_ASSERT( error );
  error->clear();

  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return QString();

  const QString raw_data_folder = rc.value( RcKeys::c_dataFolderPath ).toString();
  if( raw_data_folder.isEmpty() )
    return QString();

#ifndef Q_OS_WIN
  static const QRegularExpression windows_path( QStringLiteral( "^(?:[A-Za-z]:|\\\\)" ) ); // "D:\Data", "\\server\share"
  if( windows_path.match( raw_data_folder ).hasMatch() )
  {
    *error = QStringLiteral( "\"%1\" is a path of Windows, not of this system" ).arg( raw_data_folder );
    return QString();
  }
#endif
  return DataFolderPath::resolve( raw_data_folder, error, detect_account_name );
}

QString relativeDataFolderNotice( const QString& rc_file_path )
{
  const QString folder = RcFile::read( rc_file_path ).value( RcKeys::c_dataFolderPath ).toString();
  if( folder.isEmpty() || QDir::isAbsolutePath( folder ) )
    return QString();
  return QStringLiteral( "DataFolder/Path is not a whole path, from the drive, the server or the root: the data folder depends on where BeeBEEP is started from" );
}

QString misreadDataFolder( const QString& rc_file_path, const std::function<QString()>& detect_account_name )
{
  const QString misread = RcFile::readWithEscapedPaths( rc_file_path ).value( RcKeys::c_dataFolderPath ).toString();
  if( misread.isEmpty() || misread == RcFile::read( rc_file_path ).value( RcKeys::c_dataFolderPath ).toString() )
    return QString();

  QString error;
  const QString folder = DataFolderPath::resolve( misread, &error, detect_account_name );
  // Not QDir::absoluteFilePath(): it leaves "D:ata", relative to that drive's own current folder, as it is.
  return folder.isEmpty() ? QString() : QDir::cleanPath( QFileInfo( folder ).absoluteFilePath() );
}

QString misreadDataFolderNotice( const QString& rc_file_path, const QString& data_folder, const std::function<QString()>& detect_account_name )
{
  const QString misread = misreadDataFolder( rc_file_path, detect_account_name );
  if( misread.isEmpty() || data_folder.isEmpty() || !QFileInfo::exists( QDir( misread ).filePath( QStringLiteral( "beebeep.db" ) ) ) )
    return QString();
  if( QFileInfo( misread ) == QFileInfo( data_folder ) )
    return QString(); // two readings, one folder: "a\\b" and "a\b"
  return QStringLiteral( "DataFolder/Path is %1. There is also data in %2: versions up to 6.0.1 misread the backslashes of this line and used that folder -- nothing is moved, whose data it is only the administrator can say" )
    .arg( LogText::ownPath( data_folder ), LogText::ownPath( misread ) );
}

QStringList ownRcFiles()
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  // **No beebeep.rc on a phone**: no package carries one, and an administrator there has the platform's own
  // management, never a file beside the app.
  return {};
#elif defined( Q_OS_MACOS )
  return { QStringLiteral( "/Library/Application Support/BeeBEEP/beebeep.rc" ) };
#else
  QStringList places;
#if !defined( Q_OS_WIN )
  places.append( QStringLiteral( "/etc/beebeep/beebeep.rc" ) );
#endif
  // Beside the executable: trusted as the executable is, whoever can write there can replace it.
  const QString executable_folder = ExecutableFolder::path();
  if( !executable_folder.isEmpty() )
    places.append( QDir( executable_folder ).filePath( QStringLiteral( "beebeep.rc" ) ) );
  return places;
#endif
}

QStringList legacyInstallRcFiles()
{
#if defined( Q_OS_WIN )
  // An installed 32-bit 5.x kept its rc beside itself; only an administrator writes there.
  const QString program_files_x86 = qEnvironmentVariable( "ProgramFiles(x86)" );
  if( !program_files_x86.isEmpty() )
    return { program_files_x86 + QStringLiteral( "/BeeBEEP/beebeep.rc" ) };
#endif
  return {};
}

QString chooseRcFile( const QStringList& own_rc_files, const QStringList& legacy_install_rc_files )
{
  for( const QString& candidate : own_rc_files )
  {
    if( QFileInfo( candidate ).isFile() )
      return candidate;
  }
  for( const QString& candidate : legacy_install_rc_files )
  {
    if( QFileInfo( candidate ).isFile() && RcFile::read( candidate ).format() == RcFile::Format::Legacy5x )
      return candidate;
  }
  return own_rc_files.value( 0 );
}

QString defaultRcFilePath()
{
  return chooseRcFile( ownRcFiles(), legacyInstallRcFiles() );
}

QStringList misplacedRcFiles( const QStringList& rc_files, const QString& rc_file_in_force )
{
  const QString in_force = QFileInfo( rc_file_in_force ).canonicalFilePath();
  QStringList found;
  for( const QString& rc_file : rc_files )
  {
    const QFileInfo candidate( rc_file );
    if( !candidate.isFile() )
      continue;
    const QString canonical = candidate.canonicalFilePath();
    if( canonical == in_force || found.contains( canonical ) )
      continue;
    if( RcFile::read( canonical ).format() == RcFile::Format::Current )
      found.append( canonical );
  }
  return found;
}

QStringList unreadLegacyRcFolders()
{
#if defined( Q_OS_UNIX ) && !defined( Q_OS_MACOS )
  return { QStringLiteral( "/usr/local/etc/beebeep" ), QStringLiteral( "/usr/lib/beebeep" ), QStringLiteral( "/usr/local/lib/beebeep" ) };
#else
  return {};
#endif
}

QStringList unreadLegacyRcFiles( const QStringList& folders, const QString& rc_file_in_force )
{
  const QString in_force = QFileInfo( rc_file_in_force ).canonicalFilePath();
  QStringList found;
  for( const QString& folder : folders )
  {
    if( folder.isEmpty() )
      continue;
    const QFileInfo candidate( QDir( folder ).filePath( QStringLiteral( "beebeep.rc" ) ) );
    if( !candidate.isFile() )
      continue;
    const QString canonical = candidate.canonicalFilePath();
    if( canonical == in_force || found.contains( canonical ) )
      continue;
    if( RcFile::read( canonical ).format() == RcFile::Format::Legacy5x )
      found.append( canonical );
  }
  return found;
}

namespace
{
/**
 * @brief An ini boolean as an administrator writes one: true/false, yes/no, on/off, 1/0, any case; absent or empty keeps fallback, another word keeps it with a warning.
 *
 * **Deliberately not QVariant::toBool()**: that reads "no" and "off" as true.
 */
bool rcBool( const RcFile& rc, const RcKey& key, bool fallback, QStringList* warnings )
{
  const QString word = rc.value( key ).toString().trimmed().toLower();
  if( word.isEmpty() )
    return fallback;
  static const QStringList c_true{ QStringLiteral( "true" ), QStringLiteral( "yes" ), QStringLiteral( "on" ), QStringLiteral( "1" ) };
  static const QStringList c_false{ QStringLiteral( "false" ), QStringLiteral( "no" ), QStringLiteral( "off" ), QStringLiteral( "0" ) };
  if( c_true.contains( word ) )
    return true;
  if( c_false.contains( word ) )
    return false;
  if( warnings != nullptr )
    warnings->append( QStringLiteral( "%1: \"%2\" is not a boolean (true/false, yes/no, on/off, 1/0) -- left at %3" ).arg( key.path(), word, fallback ? QStringLiteral( "true" ) : QStringLiteral( "false" ) ) );
  return fallback;
}

/** @brief One of words as written in the list, the file's case aside; nullopt when absent or empty, or, with a warning, another word. */
std::optional<QString> rcWord( const RcFile& rc, const RcKey& key, const QStringList& words, QStringList* warnings )
{
  const QString written = rc.value( key ).toString().trimmed();
  if( written.isEmpty() )
    return std::nullopt;
  for( const QString& word : words )
  {
    if( written.compare( word, Qt::CaseInsensitive ) == 0 )
      return word;
  }
  if( warnings != nullptr )
    warnings->append( QStringLiteral( "%1: \"%2\" is not %3 -- ignored" ).arg( key.path(), written, words.join( QStringLiteral( ", " ) ) ) );
  return std::nullopt;
}

/** A boolean word of key, nullopt when the rc does not say or says another word (a warning, which names otherwise as what stays). */
std::optional<bool> rcBoolStart( const QString& rc_file_path, const RcKey& key, bool otherwise, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  // Read against both fallbacks: the same answer is the rc's own, two answers are an empty or an unknown word.
  const bool value = rcBool( rc, key, otherwise, warnings );
  return value == rcBool( rc, key, !otherwise, nullptr ) ? std::optional<bool>( value ) : std::nullopt;
}

} // anonymous namespace

PluginPolicy pluginPolicy( const QString& rc_file_path, QStringList* warnings )
{
  PluginPolicy policy;
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return policy;

  policy.enabled = rcBool( rc, RcKeys::c_pluginsEnabled, true, warnings );
  policy.allowUnsigned = rcBool( rc, RcKeys::c_pluginsAllowUnsigned, false, warnings );
  policy.allowExternal = rcBool( rc, RcKeys::c_pluginsAllowExternal, false, warnings );
  policy.dataFolderFirst = rcBool( rc, RcKeys::c_pluginsDataFolderFirst, false, warnings );
  policy.allowScreenCapture = rcBool( rc, RcKeys::c_pluginsAllowScreenCapture, true, warnings );

  // The file gives "game, utility" back as a list already and "game" as one string: toStringList() covers both.
  // **Written, it is the whole list**: the games on or off by it, whatever the platform's default. With nothing after it, or
  // "none", it disables nothing. Words that all name nothing are a slip, not a choice: as if not written.
  const QStringList words = rc.value( RcKeys::c_pluginsDisabledCategories ).toStringList();
  bool says_something = false;
  bool has_unknown_word = false;
  for( const QString& raw_word : words )
  {
    for( const QString& word : raw_word.split( QLatin1Char( ',' ), Qt::SkipEmptyParts ) )
    {
      PluginManifest::Category category = PluginManifest::Category::Game;
      if( word.trimmed().isEmpty() )
        continue;
      if( PluginManifestFile::categoryFromName( word.trimmed(), &category ) )
      {
        policy.disabledCategories.insert( category );
        says_something = true;
      }
      else if( word.trimmed().compare( QLatin1String( "none" ), Qt::CaseInsensitive ) == 0 )
        says_something = true;
      else
      {
        has_unknown_word = true;
        if( warnings != nullptr )
          warnings->append( QStringLiteral( "%1: \"%2\" names no plugin category (game, utility, communication, none) -- ignored" ).arg( RcKeys::c_pluginsDisabledCategories.path(), word.trimmed() ) );
      }
    }
  }
  if( says_something || ( rc.contains( RcKeys::c_pluginsDisabledCategories ) && !has_unknown_word ) )
    policy.gamesDecider = PluginPolicy::GamesDecider::Administrator;
  return policy;
}

HostsPolicy hostsPolicy( const QString& rc_file_path, QStringList* warnings )
{
  HostsPolicy policy;
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return policy;

  policy.ignoreUserFile = rcBool( rc, RcKeys::c_hostsIgnoreUserFile, false, warnings );
  policy.acceptOnlyFromListed = rcBool( rc, RcKeys::c_hostsAcceptOnlyFromListed, false, warnings );
  policy.announceOnlyToListed = rcBool( rc, RcKeys::c_hostsAnnounceOnlyToListed, false, warnings );
  policy.searchBeyondOwnNetwork = rcBool( rc, RcKeys::c_networkSearchBeyondOwnNetwork, true, warnings );
  return policy;
}

std::optional<SmartPasswordProtection::Level> minimumPasswordProtection( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return std::nullopt;

  const QVariant stored = rc.value( RcKeys::c_networkMinimumPasswordProtection );
  if( !stored.isValid() )
    return std::nullopt;
  const std::optional<SmartPasswordProtection::Level> minimum = SmartPasswordProtection::minimumFromName( stored.toString() );
  if( !minimum && stored.toString().trimmed().toLower() != QLatin1String( "weak" ) && warnings != nullptr )
    warnings->append( QStringLiteral( "[Network] MinimumPasswordProtection=%1 is neither medium nor strong: no minimum" ).arg( stored.toString() ) );
  return minimum;
}

bool screenshotsAllowed( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return true;

  return rcBool( rc, RcKeys::c_screenshotEnabled, true, warnings );
}

bool crashNoticeAllowed( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return true;

  const QString notice = rc.value( RcKeys::c_crashReportNotice ).toString().trimmed().toLower();
  if( notice == QLatin1String( "off" ) )
    return false;
  if( !notice.isEmpty() && notice != QLatin1String( "on" ) && warnings != nullptr )
    warnings->append( QStringLiteral( "[CrashReport] Notice=%1 is neither on nor off: on, as by default" ).arg( notice ) );
  return true;
}

UpdatePolicy updatePolicy( const QString& rc_file_path, QStringList* warnings )
{
  UpdatePolicy policy;
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return policy;

  const QString check = rc.value( RcKeys::c_updatesCheck ).toString().trimmed().toLower();
  if( check == QLatin1String( "off" ) )
    policy.checks = false;
  else if( !check.isEmpty() && check != QLatin1String( "notify" ) && warnings != nullptr )
    warnings->append( QStringLiteral( "[Updates] Check=%1 is neither off nor notify: checking, as by default" ).arg( check ) );

  const QString source = rc.value( RcKeys::c_updatesSource ).toString().trimmed();
  if( !source.isEmpty() )
  {
    const QUrl url( source, QUrl::StrictMode );
    if( url.isValid() && url.scheme() == QLatin1String( "https" ) && !url.host().isEmpty() )
      policy.source = source;
    else if( warnings != nullptr )
      warnings->append( QStringLiteral( "[Updates] Source is not an https URL (host \"%1\"): reading the default one" ).arg( url.host() ) ); // never its path, which may be private
  }
  return policy;
}

CataloguePolicy cataloguePolicy( const QString& rc_file_path, QStringList* warnings )
{
  CataloguePolicy policy;
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return policy;

  const QString fetch = rc.value( RcKeys::c_catalogueFetch ).toString().trimmed().toLower();
  if( fetch == QLatin1String( "off" ) )
    policy.fetches = false;
  else if( !fetch.isEmpty() && fetch != QLatin1String( "on" ) && warnings != nullptr )
    warnings->append( QStringLiteral( "[Catalogue] Fetch=%1 is neither on nor off: reading it, as by default" ).arg( fetch ) );

  const QString source = rc.value( RcKeys::c_catalogueSource ).toString().trimmed();
  if( !source.isEmpty() )
  {
    const QUrl url( source, QUrl::StrictMode );
    if( url.isValid() && url.scheme() == QLatin1String( "https" ) && !url.host().isEmpty() )
      policy.source = source;
    else if( warnings != nullptr )
      warnings->append( QStringLiteral( "[Catalogue] Source is not an https address (host \"%1\"): not used" ).arg( url.host() ) ); // never its path, which may be private
  }
  return policy;
}

CirclesPolicy circlesPolicy( const QString& rc_file_path, QStringList* warnings )
{
  CirclesPolicy policy;
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return policy;

  if( rc.contains( RcKeys::c_circlesNames ) )
  {
    CircleList circles;
    for( const QString& name : rc.value( RcKeys::c_circlesNames ).toStringList() )
    {
      if( name.trimmed().isEmpty() )
        continue; // "Names=" is an empty list, not a refused name
      // The administrator's file: a name too long is shortened, as on every
      // machine this file reaches, and said.
      CircleRefusal refusal = CircleRefusal::None;
      const CircleName fitted = CircleName::fitted( name, &refusal );
      if( refusal == CircleRefusal::None )
      {
        refusal = circles.add( fitted.text() );
        if( refusal == CircleRefusal::None && fitted.key() != CircleName::keyOf( name ) && warnings != nullptr )
          warnings->append( QStringLiteral( "%1: the circle \"%2\" is longer than %3 characters -- used as \"%4\"" )
                              .arg( RcKeys::c_circlesNames.path(), name.trimmed(), QString::number( CircleName::c_maxLength ), fitted.text() ) );
      }
      if( refusal != CircleRefusal::None && warnings != nullptr )
      {
        const QString refused_character = CircleName::refusedCharacter( name );
        warnings->append( QStringLiteral( "%1: the circle \"%2\" is left out: %3%4" )
                            .arg( RcKeys::c_circlesNames.path(), name, CircleRefusalWords::refusalText( refusal ),
                                  refused_character.isEmpty() ? QString() : QStringLiteral( " (\"%1\")" ).arg( refused_character ) ) );
      }
    }
    policy.circles = circles;
  }
  return policy;
}

PublicAnnouncementsPolicy publicAnnouncementsPolicy( const QString& rc_file_path, QStringList* warnings )
{
  PublicAnnouncementsPolicy policy;
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return policy;

  // Locked only by a word: "HearPeopleNearby=" leaves the choice to the person.
  if( !rc.value( RcKeys::c_publicAnnouncementsHearPeopleNearby ).toString().trimmed().isEmpty() )
    policy.hearsPeopleNearby = rcBool( rc, RcKeys::c_publicAnnouncementsHearPeopleNearby, false, warnings );
  if( !rc.value( RcKeys::c_publicAnnouncementsShowBusinesses ).toString().trimmed().isEmpty() )
    policy.showsBusinesses = rcBool( rc, RcKeys::c_publicAnnouncementsShowBusinesses, false, warnings );
  policy.hearsSos = rcBool( rc, RcKeys::c_publicAnnouncementsHearSos, true, warnings );
  return policy;
}

std::optional<bool> alwaysDeleteSecurely( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing || rc.value( RcKeys::c_securityAlwaysDeleteSecurely ).toString().trimmed().isEmpty() )
    return std::nullopt; // locked only by a word
  return rcBool( rc, RcKeys::c_securityAlwaysDeleteSecurely, false, warnings );
}

bool turnsBluetoothOff( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing || rc.value( RcKeys::c_bluetoothEnabled ).toString().trimmed().isEmpty() )
    return false;
  return !rcBool( rc, RcKeys::c_bluetoothEnabled, false, warnings );
}

std::optional<bool> voiceMessages( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing || rc.value( RcKeys::c_chatVoiceMessages ).toString().trimmed().isEmpty() )
    return std::nullopt; // locked only by a word
  return rcBool( rc, RcKeys::c_chatVoiceMessages, false, warnings );
}

std::optional<MessageRetention::Rule> keepMessages( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  // A comma makes a list of the value, which has no text of its own: it would read as no rule at all.
  const QString written = rc.value( RcKeys::c_chatKeepMessages ).toStringList().join( QStringLiteral( ", " ) ).trimmed();
  if( written.isEmpty() )
    return std::nullopt; // locked only by a word
  bool ok = false;
  const MessageRetention::Rule rule = MessageRetention::ruleFromWord( written, &ok );
  if( !ok && warnings != nullptr )
  {
    QStringList words;
    for( int i = 0; i < static_cast<int>( MessageRetention::Rule::NumRules ); ++i )
      words.append( MessageRetention::wordOf( static_cast<MessageRetention::Rule>( i ) ) );
    warnings->append( QStringLiteral( "%1: \"%2\" is not %3 -- the messages are kept forever, and nobody here can change it" )
                        .arg( RcKeys::c_chatKeepMessages.path(), written, words.join( QStringLiteral( ", " ) ) ) );
  }
  return rule;
}

DisplayNameRule displayNameRule( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  DisplayNameRule::Source source = DisplayNameRule::Source::Smart;
  if( const std::optional<QString> written = rcWord( rc, RcKeys::c_identityDisplayNameSource,
                                                     { QStringLiteral( "smart" ), QStringLiteral( "account" ), QStringLiteral( "fullname" ), QStringLiteral( "directory" ) }, warnings ) )
    source = *written == QLatin1String( "fullname" )    ? DisplayNameRule::Source::FullName
             : *written == QLatin1String( "directory" ) ? DisplayNameRule::Source::Directory
             : *written == QLatin1String( "account" )   ? DisplayNameRule::Source::Account
                                                        : DisplayNameRule::Source::Smart;
  const std::optional<QString> order = rcWord( rc, RcKeys::c_identityFullNameOrder, { QStringLiteral( "firstLast" ), QStringLiteral( "lastFirst" ) }, warnings );
  DisplayNameRule rule( source, order == QStringLiteral( "lastFirst" ) ? DisplayNameRule::Order::LastFirst : DisplayNameRule::Order::FirstLast, order.has_value() );
  rule.setChangeAllowed( rcBool( rc, RcKeys::c_identityAllowDisplayNameChange, true, warnings ) );
  return rule;
}

bool beepSend( const QString& rc_file_path, QStringList* warnings )
{
  return rcBool( RcFile::read( rc_file_path ), RcKeys::c_beepSend, true, warnings );
}

bool keyChangesWaitForThePerson( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing || rc.value( RcKeys::c_securityAutoAcceptKeyChanges ).toString().trimmed().isEmpty() )
    return false; // the person decides
  // An unreadable word: rcBool() warns and falls back to false, the protection.
  if( !rcBool( rc, RcKeys::c_securityAutoAcceptKeyChanges, false, warnings ) )
    return true;
  if( warnings != nullptr )
    warnings->append( QStringLiteral( "%1: only false is an administrator's choice (every changed key waits for the person) -- true is ignored, the person decides" )
                        .arg( RcKeys::c_securityAutoAcceptKeyChanges.path() ) );
  return false;
}

bool passwordHoldersAreContacts( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return false;
  return rcBool( rc, RcKeys::c_networkPasswordHoldersAreContacts, false, warnings );
}

bool officeLocked( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return false;
  return rcBool( rc, RcKeys::c_officeLocked, false, warnings );
}

std::optional<bool> startAtLoginDefault( const QString& rc_file_path )
{
  const RcFile rc = RcFile::read( rc_file_path );
  const QVariant value = rc.value( RcKeys::c_windowStartAtLogin );
  if( !value.isValid() )
    return std::nullopt;
  return value.toBool();
}

std::optional<int> awayAfterMinutesDefault( const QString& rc_file_path, QStringList* warnings )
{
  constexpr int c_longest = 30;
  const RcFile rc = RcFile::read( rc_file_path );
  const QString text = rc.value( RcKeys::c_presenceAwayAfterMinutes ).toString().trimmed();
  if( text.isEmpty() )
    return std::nullopt;
  bool ok = false;
  const int minutes = text.toInt( &ok );
  if( !ok )
  {
    if( warnings != nullptr )
      warnings->append( QStringLiteral( "%1: \"%2\" is not a number of minutes -- ignored" ).arg( RcKeys::c_presenceAwayAfterMinutes.path(), text ) );
    return std::nullopt;
  }
  const int clamped = std::clamp( minutes, 0, c_longest );
  if( clamped != minutes && warnings != nullptr )
    warnings->append( QStringLiteral( "%1: %2 is outside 0..%3 -- taken as %4" ).arg( RcKeys::c_presenceAwayAfterMinutes.path() ).arg( minutes ).arg( c_longest ).arg( clamped ) );
  return clamped;
}

std::optional<QString> beepSoundDefault( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  const QString value = rc.value( RcKeys::c_notificationsBeepSound ).toString().trimmed().toLower();
  if( value.isEmpty() )
    return std::nullopt;
  if( !BeepSoundNames::isKnown( value ) || value == BeepSoundNames::c_own )
  {
    if( warnings != nullptr )
      warnings->append( QStringLiteral( "%1: \"%2\" is not beebeep, beebeep5 or system -- ignored" ).arg( RcKeys::c_notificationsBeepSound.path(), value ) );
    return std::nullopt;
  }
  return value;
}

std::optional<bool> flashWindowDefault( const QString& rc_file_path, QStringList* warnings )
{
  return rcBoolStart( rc_file_path, RcKeys::c_notificationsFlashWindow, true, warnings );
}

std::optional<bool> showWindowDefault( const QString& rc_file_path, QStringList* warnings )
{
  return rcBoolStart( rc_file_path, RcKeys::c_notificationsShowWindow, false, warnings );
}

std::optional<bool> newMessagesBarDefault( const QString& rc_file_path, QStringList* warnings )
{
  return rcBoolStart( rc_file_path, RcKeys::c_notificationsNewMessagesBar, false, warnings );
}

FileTransferPolicy fileTransferPolicy( const QString& rc_file_path )
{
  FileTransferPolicy policy;
  const RcFile rc = RcFile::read( rc_file_path );
  // The file gives "pdf, docx" back as a list already and "pdf" as one string: toStringList() covers both.
  for( const QString& part : rc.value( RcKeys::c_fileTransferAllowedExtensions ).toStringList() )
  {
    for( QString item : part.split( QLatin1Char( ',' ) ) )
    {
      item = item.trimmed().toLower();
      if( item.isEmpty() )
        continue;
      if( item == QStringLiteral( "*" ) || item == QStringLiteral( "*.*" ) )
        return FileTransferPolicy(); // every file
      if( item == QStringLiteral( "*." ) || item == QStringLiteral( "." ) )
      {
        policy.allowsNoExtension = true;
        continue;
      }
      while( item.startsWith( QLatin1Char( '*' ) ) || item.startsWith( QLatin1Char( '.' ) ) )
        item.remove( 0, 1 );
      if( !item.isEmpty() && !policy.extensions.contains( item ) )
        policy.extensions.append( item );
    }
  }
  policy.restricted = policy.allowsNoExtension || !policy.extensions.isEmpty();
  return policy;
}

QList<QPair<QString, QString>> namedParameters( const QString& rc_file_path )
{
  QList<QPair<QString, QString>> parameters;
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing )
    return parameters;
  for( const RcParameterSection& section : RcKeys::parameterSections() )
  {
    for( const QString& name : section.names() )
    {
      const QString path = QString::fromLatin1( section.section ) + QLatin1Char( '/' ) + name;
      if( rc.contains( path ) )
        parameters.append( { name, rc.value( path ).toString().trimmed() } );
    }
  }
  return parameters;
}

std::optional<QString> usersFilterStart( const QString& rc_file_path, QStringList* warnings )
{
  return rcWord( RcFile::read( rc_file_path ), RcKeys::c_usersFilter,
                 { QStringLiteral( "all" ), QStringLiteral( "contacts" ), QStringLiteral( "online" ), QStringLiteral( "favorites" ),
                   QStringLiteral( "groups" ) }, warnings );
}

std::optional<QString> usersSortStart( const QString& rc_file_path, QStringList* warnings )
{
  return rcWord( RcFile::read( rc_file_path ), RcKeys::c_usersSort, { QStringLiteral( "byReach" ), QStringLiteral( "byName" ) }, warnings );
}

std::optional<QString> textSizeDefault( const QString& rc_file_path, QStringList* warnings )
{
  return rcWord( RcFile::read( rc_file_path ), RcKeys::c_appearanceTextSize,
                 { QStringLiteral( "Small" ), QStringLiteral( "Default" ), QStringLiteral( "Large" ), QStringLiteral( "Larger" ), QStringLiteral( "Largest" ) }, warnings );
}

std::optional<bool> alwaysShowSearchDefault( const QString& rc_file_path, QStringList* warnings )
{
  return rcBoolStart( rc_file_path, RcKeys::c_appearanceAlwaysShowSearch, true, warnings );
}

std::optional<bool> archiveInSideBarStart( const QString& rc_file_path, QStringList* warnings )
{
  return rcBoolStart( rc_file_path, RcKeys::c_appearanceArchiveInSideBar, true, warnings );
}

std::optional<bool> beepInSideBarStart( const QString& rc_file_path, QStringList* warnings )
{
  return rcBoolStart( rc_file_path, RcKeys::c_appearanceBeepInSideBar, false, warnings );
}

std::optional<bool> listPhotosShown( const QString& rc_file_path, QStringList* warnings )
{
  const RcFile rc = RcFile::read( rc_file_path );
  if( rc.format() == RcFile::Format::Missing || rc.value( RcKeys::c_usersShowPhotos ).toString().trimmed().isEmpty() )
    return std::nullopt; // locked only by a word
  return rcBool( rc, RcKeys::c_usersShowPhotos, true, warnings );
}

std::optional<bool> chatWindowsEnabled( const QString& rc_file_path, QStringList* warnings )
{
  return rcBoolStart( rc_file_path, RcKeys::c_chatWindowsEnabled, false, warnings );
}

std::optional<bool> chatWindowsEveryChat( const QString& rc_file_path, QStringList* warnings )
{
  return rcBoolStart( rc_file_path, RcKeys::c_chatWindowsEveryChat, false, warnings );
}

std::optional<bool> usersCompactListStart( const QString& rc_file_path, QStringList* warnings )
{
  return rcBoolStart( rc_file_path, RcKeys::c_usersCompactList, false, warnings );
}

std::optional<bool> usersShowDeviceNamesStart( const QString& rc_file_path, QStringList* warnings )
{
  return rcBoolStart( rc_file_path, RcKeys::c_usersShowDeviceNames, false, warnings );
}

std::optional<int> usersJustFoundMinutes( const QString& rc_file_path, QStringList* warnings )
{
  const QString written = RcFile::read( rc_file_path ).value( RcKeys::c_usersJustFoundMinutes ).toString().trimmed();
  if( written.isEmpty() )
    return std::nullopt;
  bool ok = false;
  const int minutes = written.toInt( &ok );
  if( ok )
    return minutes;
  if( warnings != nullptr )
    warnings->append( QStringLiteral( "%1: \"%2\" is not a whole number of minutes -- ignored" ).arg( RcKeys::c_usersJustFoundMinutes.path(), written ) );
  return std::nullopt;
}

bool showsWelcome( const QString& rc_file_path, QStringList* warnings )
{
  return rcBoolStart( rc_file_path, RcKeys::c_windowShowWelcome, true, warnings ).value_or( true );
}

std::optional<QString> windowStart( const QString& rc_file_path, QStringList* warnings )
{
  return rcWord( RcFile::read( rc_file_path ), RcKeys::c_windowStart, { QStringLiteral( "normal" ), QStringLiteral( "minimized" ), QStringLiteral( "tray" ) }, warnings );
}

} // namespace RcPolicy
