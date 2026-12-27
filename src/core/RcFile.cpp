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

#include "RcFile.h"
#include "LegacyRcKeys.h"
#include "RcKeys.h"
#include "SupportRedaction.h"

#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSettings>

#include <algorithm>
#include <limits>

namespace
{
constexpr auto c_generalSection = "General"; // QSettings' name for the keys before any section

QString lowered( const QString& path )
{
  return path.toLower();
}

QString valueText( const QVariant& value )
{
  return value.typeId() == QMetaType::QStringList ? value.toStringList().join( QStringLiteral( ", " ) ) : value.toString();
}

/** @brief A comma list as an administrator writes it, whether QSettings split it or not. */
QStringList listOf( const QVariant& value )
{
  QStringList items;
  for( const QString& part : value.toStringList() )
  {
    for( const QString& item : part.split( QLatin1Char( ',' ) ) )
    {
      if( !item.trimmed().isEmpty() )
        items.append( item.trimmed() );
    }
  }
  return items;
}

/** @brief A 5.x boolean, as the 5.x client read it: QVariant::toBool() of the text. */
bool bool5x( const QVariant& value )
{
  return value.toBool();
}

/**
 * @brief A line's value as the log and the support file say it.
 *
 * **What is secret is marked in the keys' own tables**; the name's own
 * sound (SupportRedaction) comes after, for a plugin's key. **A key nobody
 * knows never says its value**: "Pasword" mistyped is one, and its name
 * alone tells the administrator what to correct. **Nor a line joined with
 * the one after it**: that one may be the secret's, name and value.
 */
QString saidValue( const RcFileLine& line, const QString& path )
{
  const LegacyRcKey* legacy_key = LegacyRcKeys::find( line.section, line.key );
  const std::span<const RcKey> keys = RcKeys::all();
  const bool is_secret = ( legacy_key != nullptr && legacy_key->isSecret )
                      || std::any_of( keys.begin(), keys.end(), [ &path ]( const RcKey& key ) { return key.isSecret && key.path().compare( path, Qt::CaseInsensitive ) == 0; } );
  if( is_secret )
    return QLatin1String( SupportRedaction::c_removed );
  if( ( line.verdict == RcFileLine::Verdict::Unknown || line.isJoined ) && SupportRedaction::ruleFor( path ) != SupportRedaction::Rule::Remove )
    return QLatin1String( line.value.trimmed().isEmpty() ? SupportRedaction::c_empty : SupportRedaction::c_set );
  return SupportRedaction::shownValue( path, line.value );
}

QString legacyPath( const char* section, const char* key )
{
  return QString::fromLatin1( section ) + QLatin1Char( '/' ) + QString::fromLatin1( key );
}

/** @brief The keys whose value is a path: read as an administrator writes one, never through the ini's escapes. */
bool isPathKey( const QString& lowered_path )
{
  static const QStringList path_keys = { lowered( RcKeys::c_dataFolderPath.path() ), QStringLiteral( "beebeep/datafolderpath" ) };
  return path_keys.contains( lowered_path );
}

/**
 * @brief A path as an administrator means it after its "=": "\\server\share\{account}", "D:\Data", in quotes or not.
 *
 * **The rule**: any run of backslashes is one separator, but two or more
 * at the very start are the two of a server's name. A path written plain,
 * with each backslash doubled as an ini asks, or half and half is then one
 * and the same path.
 *
 * **Deliberately not what QSettings makes of it**: an ini takes every
 * backslash as an escape, so "\\server\beebeep\{account}" comes back as
 * "\server", a backspace and "eebeepaccount}" -- another folder, the same
 * one for every account.
 */
QString pathAsWritten( const QString& written )
{
  QString path = written.trimmed();
  if( const qsizetype closing = path.startsWith( QLatin1Char( '"' ) ) ? path.indexOf( QLatin1Char( '"' ), 1 ) : -1; closing > 0 )
    path = path.mid( 1, closing - 1 );
  else if( const qsizetype comment = path.indexOf( QLatin1Char( ';' ) ); comment >= 0 )
    path = path.left( comment ).trimmed(); // as QSettings: a comment may follow a value

  static const QRegularExpression runs( QStringLiteral( "\\\\+" ) );
  const bool names_server = path.startsWith( QLatin1String( "\\\\" ) );
  path.replace( runs, QStringLiteral( "\\" ) );
  return names_server ? QLatin1Char( '\\' ) + path : path;
}

/** @brief Whether the line goes on into the next one for QSettings: its last backslash escapes the line's end, not another backslash. */
bool joinsTheNextLine( const QString& line )
{
  qsizetype backslashes = 0;
  while( backslashes < line.size() && line.at( line.size() - 1 - backslashes ) == QLatin1Char( '\\' ) )
    ++backslashes;
  return backslashes % 2 == 1;
}

/** @brief What the file's own text says, beside what QSettings makes of it. */
struct WrittenText
{
  QHash<QString, int> order;     // lower-case "section/key" -> its index
  QHash<QString, QString> paths; // lower-case "section/key" -> the path, for isPathKey()
  QStringList joinedKeys;        // the keys whose line goes on into the next one
};

/**
 * @brief Reads the file's text for what QSettings does not give: the keys' order, the paths as written.
 *
 * QSettings gives the keys sorted; the log follows the file. A key spelled
 * in a way this simple reading misses (an escape) gets no index and comes
 * last.
 */
WrittenText readText( const QString& rc_file_path )
{
  WrittenText text;
  QFile file( rc_file_path );
  if( !file.open( QIODevice::ReadOnly ) )
    return text;
  QString section;
  int index = 0;
  for( const QByteArray& raw_line : file.readAll().split( '\n' ) )
  {
    const QString line = QString::fromUtf8( raw_line ).trimmed();
    if( line.isEmpty() || line.startsWith( QLatin1Char( ';' ) ) || line.startsWith( QLatin1Char( '#' ) ) )
      continue;
    if( line.startsWith( QLatin1Char( '[' ) ) && line.endsWith( QLatin1Char( ']' ) ) )
    {
      section = QString::fromUtf8( QByteArray::fromPercentEncoding( line.mid( 1, line.size() - 2 ).trimmed().toUtf8() ) );
      if( section.compare( QLatin1String( c_generalSection ), Qt::CaseInsensitive ) == 0 )
        section.clear();
      continue;
    }
    const qsizetype equals = line.indexOf( QLatin1Char( '=' ) );
    if( equals <= 0 )
      continue;
    QString key = QString::fromUtf8( QByteArray::fromPercentEncoding( line.left( equals ).trimmed().toUtf8() ) );
    key.replace( QLatin1Char( '\\' ), QLatin1Char( '/' ) );
    const QString path = section.isEmpty() ? key : section + QLatin1Char( '/' ) + key;
    if( joinsTheNextLine( line ) )
      text.joinedKeys.append( path );
    if( isPathKey( lowered( path ) ) )
      text.paths.insert( lowered( path ), pathAsWritten( line.mid( equals + 1 ) ) ); // the last one written, as QSettings
    if( !text.order.contains( lowered( path ) ) )
      text.order.insert( lowered( path ), index++ );
  }
  return text;
}
/** @brief Two 5.x values alike as a 5.x client read them: trimmed, any case, a boolean as true/1 or false/0. */
bool sameLegacyValue( const QString& written, const QString& default_value )
{
  const auto normalized = []( const QString& value )
  {
    const QString text = value.trimmed().toLower();
    if( text == QLatin1String( "1" ) )
      return QStringLiteral( "true" );
    if( text == QLatin1String( "0" ) )
      return QStringLiteral( "false" );
    return text;
  };
  return normalized( written ) == normalized( default_value );
}
} // anonymous namespace

RcFile RcFile::read( const QString& rc_file_path )
{
  return read( rc_file_path, true );
}

RcFile RcFile::readWithEscapedPaths( const QString& rc_file_path )
{
  return read( rc_file_path, false );
}

RcFile RcFile::read( const QString& rc_file_path, bool paths_as_written )
{
  RcFile rc;
  rc.m_filePath = rc_file_path;
  if( rc_file_path.isEmpty() || !QFileInfo( rc_file_path ).isFile() )
    return rc;

  // Read only: never setValue(), never sync() -- the file stays as written.
  const QSettings settings( rc_file_path, QSettings::IniFormat );
  QHash<QString, QVariant> written;
  QStringList written_paths = settings.allKeys();
  for( const QString& path : std::as_const( written_paths ) )
    written.insert( lowered( path ), settings.value( path ) );
  const WrittenText text = readText( rc_file_path );
  for( auto it = text.paths.cbegin(); it != text.paths.cend(); ++it )
  {
    if( paths_as_written && written.contains( it.key() ) )
      written.insert( it.key(), it.value() );
  }
  // QSettings joins such a line with the next one, a [Section] too: the keys after it are lost, or read as another section's.
  for( const QString& path : text.joinedKeys )
    rc.m_warnings.append( QStringLiteral( "%1 ends with a backslash, which joins it with the line after it -- write it without" ).arg( path ) );

  const QString version_path = lowered( RcKeys::c_policyVersion.path() );
  if( written.contains( version_path ) )
  {
    rc.m_format = Format::Current;
    bool is_number = false;
    const int version = written.value( version_path ).toString().trimmed().toInt( &is_number );
    if( is_number && version > 0 )
      rc.m_formatVersion = version;
    else
      rc.m_warnings.append( QStringLiteral( "%1 \"%2\" is not a positive number -- the file is read as this version's" )
                              .arg( RcKeys::c_policyVersion.path(), valueText( written.value( version_path ) ) ) );
  }
  else
    rc.m_format = Format::Legacy5x;

  rc.m_values = written;
  QHash<QString, RcFileLine> legacy_lines;
  if( rc.m_format == Format::Legacy5x )
    rc.translate5x( written, legacy_lines );

  std::stable_sort( written_paths.begin(), written_paths.end(), [&order = text.order]( const QString& left, const QString& right ) {
    return order.value( lowered( left ), std::numeric_limits<int>::max() ) < order.value( lowered( right ), std::numeric_limits<int>::max() );
  } );
  for( const QString& path : std::as_const( written_paths ) )
  {
    const qsizetype slash = path.lastIndexOf( QLatin1Char( '/' ) );
    RcFileLine line;
    line.section = slash < 0 ? QString() : path.left( slash );
    line.key = slash < 0 ? path : path.mid( slash + 1 );
    line.value = valueText( settings.value( path ) );
    if( RcKeys::isKnown( line.section, line.key ) )
      line.verdict = RcFileLine::Verdict::Used;
    else if( legacy_lines.contains( lowered( path ) ) )
    {
      const RcFileLine& legacy = legacy_lines.value( lowered( path ) );
      line.verdict = legacy.verdict;
      line.otherKey = legacy.otherKey;
    }
    line.isJoined = text.joinedKeys.contains( path, Qt::CaseInsensitive );
    rc.m_lines.append( line );
  }
  return rc;
}

void RcFile::translate5x( const QHash<QString, QVariant>& written, QHash<QString, RcFileLine>& legacy_lines )
{
  // Every 5.x key written gets its table's verdict first; the used ones are then decided below.
  for( const LegacyRcKey& entry : LegacyRcKeys::all() )
  {
    const QString path = lowered( legacyPath( entry.section, entry.key ) );
    if( !written.contains( path ) )
      continue;
    RcFileLine line;
    line.verdict = entry.verdict == LegacyRcKey::Verdict::NoMeaning ? RcFileLine::Verdict::NoMeaning : RcFileLine::Verdict::NotUsed;
    legacy_lines.insert( path, line );
  }

  QHash<QString, QVariant> translated; // lower-case new path -> value
  QHash<QString, QStringList> sources; // lower-case new path -> the 5.x paths it came from
  const auto give = [&]( const RcKey& new_key, const QVariant& value, const QStringList& from ) {
    translated.insert( lowered( new_key.path() ), value );
    sources.insert( lowered( new_key.path() ), from );
    for( const QString& path : from )
    {
      legacy_lines[path].verdict = RcFileLine::Verdict::UsedAs;
      legacy_lines[path].otherKey = new_key.path();
    }
  };
  const auto alone = [&]( const QString& path, const char* section, const char* partner ) {
    legacy_lines[path].verdict = RcFileLine::Verdict::NotUsedAlone;
    legacy_lines[path].otherKey = legacyPath( section, partner );
  };
  const auto has = [&written]( const QString& path ) { return written.contains( path ); };

  for( const auto& [translation, new_key] : { std::pair{ LegacyRcKey::Translation::HostsAnnounceOnlyToListed, &RcKeys::c_hostsAnnounceOnlyToListed },
                                              std::pair{ LegacyRcKey::Translation::HostsAcceptOnlyFromListed, &RcKeys::c_hostsAcceptOnlyFromListed } } )
  {
    for( const LegacyRcKey& entry : LegacyRcKeys::all() )
    {
      const QString path = lowered( legacyPath( entry.section, entry.key ) );
      if( entry.translation == translation && has( path ) )
        give( *new_key, bool5x( written.value( path ) ) ? QStringLiteral( "true" ) : QStringLiteral( "false" ), { path } );
    }
  }

  // The data folder: 5.x put the account's folder under its path, or under its own default; this version's default is the account's already.
  const QString folder_path = lowered( QStringLiteral( "BeeBEEP/DataFolderPath" ) );
  const QString account_path = lowered( QStringLiteral( "BeeBEEP/AddAccountNameToDataFolder" ) );
  const QString folder = written.value( folder_path ).toString().trimmed();
  const bool add_account = has( account_path ) && bool5x( written.value( account_path ) );
  if( !folder.isEmpty() )
  {
    QString new_folder = folder;
    if( add_account )
    {
      while( new_folder.endsWith( QLatin1Char( '/' ) ) || new_folder.endsWith( QLatin1Char( '\\' ) ) )
        new_folder.chop( 1 );
      new_folder += QStringLiteral( "/{account}" );
    }
    give( RcKeys::c_dataFolderPath, new_folder, has( account_path ) ? QStringList{ folder_path, account_path } : QStringList{ folder_path } );
  }
  else if( add_account )
    alone( account_path, "BeeBEEP", "DataFolderPath" );

  // The workgroups: the filter on locks them as the circles, off locks none; either alone tells nothing.
  const QString workgroups_path = lowered( QStringLiteral( "Network/Workgroups" ) );
  const QString filter_path = lowered( QStringLiteral( "Network/AcceptConnectionsOnlyFromWorkgroups" ) );
  if( has( filter_path ) && !bool5x( written.value( filter_path ) ) )
    give( RcKeys::c_circlesNames, QStringList(), { filter_path } );
  else if( has( filter_path ) && has( workgroups_path ) )
    give( RcKeys::c_circlesNames, listOf( written.value( workgroups_path ) ), { workgroups_path, filter_path } );
  else if( has( filter_path ) )
    alone( filter_path, "Network", "Workgroups" );
  else if( has( workgroups_path ) )
    alone( workgroups_path, "Network", "AcceptConnectionsOnlyFromWorkgroups" );

  const QString updates_path = lowered( QStringLiteral( "Tools/SearchForNewVersionAtStartup" ) );
  if( has( updates_path ) )
    give( RcKeys::c_updatesCheck, bool5x( written.value( updates_path ) ) ? QStringLiteral( "notify" ) : QStringLiteral( "off" ), { updates_path } );

  const QString voice_path = lowered( QStringLiteral( "BeeBEEP/DisableVoiceMessages" ) );
  if( has( voice_path ) )
    give( RcKeys::c_chatVoiceMessages, bool5x( written.value( voice_path ) ) ? QStringLiteral( "false" ) : QStringLiteral( "true" ), { voice_path } );

  // The full name shown: only true says something -- 5.x's false left the nickname the user's own, never locked.
  const QString full_name_path = lowered( QStringLiteral( "BeeBEEP/UseUserFullName" ) );
  if( has( full_name_path ) && bool5x( written.value( full_name_path ) ) )
    give( RcKeys::c_identityDisplayNameSource, QStringLiteral( "fullname" ), { full_name_path } );

  // Whether the person may change their name: the same question, the same value.
  const QString edit_nickname_path = lowered( QStringLiteral( "BeeBEEP/AllowEditNickname" ) );
  if( has( edit_nickname_path ) )
    give( RcKeys::c_identityAllowDisplayNameChange, bool5x( written.value( edit_nickname_path ) ) ? QStringLiteral( "true" ) : QStringLiteral( "false" ), { edit_nickname_path } );

  const QString chat_with_all_path = lowered( QStringLiteral( "BeeBEEP/EnableChatWithAllUsers" ) );
  if( has( chat_with_all_path ) )
    give( RcKeys::c_beepSend, bool5x( written.value( chat_with_all_path ) ) ? QStringLiteral( "true" ) : QStringLiteral( "false" ), { chat_with_all_path } );

  const QString online_only_path = lowered( QStringLiteral( "Gui/ShowOnlyOnlineUsers" ) );
  if( has( online_only_path ) )
    give( RcKeys::c_usersFilter, bool5x( written.value( online_only_path ) ) ? QStringLiteral( "online" ) : QStringLiteral( "all" ), { online_only_path } );
  // Every new chat in a floating window: every chat in its own, which needs the windows allowed. Only true says something;
  // 5.x read it as the default of ShowChatsInOneWindow and never wrote it.
  const QString floating_path = lowered( QStringLiteral( "Gui/AlwaysOpenNewFloatingChat" ) );
  if( has( floating_path ) && bool5x( written.value( floating_path ) ) )
  {
    give( RcKeys::c_chatWindowsEnabled, QStringLiteral( "true" ), { floating_path } );
    give( RcKeys::c_chatWindowsEveryChat, QStringLiteral( "true" ), { floating_path } );
  }
  const QString photos_path = lowered( QStringLiteral( "Gui/ShowUserPhoto" ) );
  if( has( photos_path ) )
    give( RcKeys::c_usersShowPhotos, bool5x( written.value( photos_path ) ) ? QStringLiteral( "true" ) : QStringLiteral( "false" ), { photos_path } );
  // The computer's name after the person's: only true says something -- 5.x wrote false for everybody, and it would undo each one's choice at every start.
  const QString host_name_path = lowered( QStringLiteral( "BeeBEEP/AppendHostNameToUserName" ) );
  if( has( host_name_path ) && bool5x( written.value( host_name_path ) ) )
    give( RcKeys::c_usersShowDeviceNames, QStringLiteral( "true" ), { host_name_path } );
  // No connection wizard: only true says something, 5.x wrote false for everybody.
  const QString easy_path = lowered( QStringLiteral( "BeeBEEP/UseEasyConnection" ) );
  if( has( easy_path ) && bool5x( written.value( easy_path ) ) )
    give( RcKeys::c_windowShowWelcome, QStringLiteral( "false" ), { easy_path } );
  // The main window raised at a new message: only true says something, 5.x wrote false for everybody.
  const QString raise_window_path = lowered( QStringLiteral( "Gui/RaiseMainWindowOnNewMessageArrived" ) );
  if( has( raise_window_path ) && bool5x( written.value( raise_window_path ) ) )
    give( RcKeys::c_notificationsShowWindow, QStringLiteral( "true" ), { raise_window_path } );
  // The start: the tray over minimized; both false, the window opened.
  const QString tray_path = lowered( QStringLiteral( "Gui/LoadOnTrayAtStartup" ) );
  const QString minimized_path = lowered( QStringLiteral( "Gui/ShowMinimizedAtStartup" ) );
  if( has( tray_path ) || has( minimized_path ) )
  {
    QStringList from;
    if( has( tray_path ) )
      from << tray_path;
    if( has( minimized_path ) )
      from << minimized_path;
    const QString start = has( tray_path ) && bool5x( written.value( tray_path ) )               ? QStringLiteral( "tray" )
                          : has( minimized_path ) && bool5x( written.value( minimized_path ) ) ? QStringLiteral( "minimized" )
                                                                                                : QStringLiteral( "normal" );
    give( RcKeys::c_windowStart, start, from );
  }
  const QString sorting_path = lowered( QStringLiteral( "Gui/UserSortingMode" ) );
  if( has( sorting_path ) )
    give( RcKeys::c_usersSort, written.value( sorting_path ).toString().trimmed() == QStringLiteral( "1" ) ? QStringLiteral( "byName" ) : QStringLiteral( "byReach" ),
          { sorting_path } );

  const QString extensions_path = lowered( QStringLiteral( "BeeBEEP/AllowedFileExtensionsInFileTransfer" ) );
  if( has( extensions_path ) )
  {
    // 5.x dropped "*." and "." from its list; here "*." means "files without an extension".
    QStringList extensions = listOf( written.value( extensions_path ) );
    extensions.removeIf( []( const QString& item ) { return item == QStringLiteral( "*." ) || item == QStringLiteral( "." ); } );
    give( RcKeys::c_fileTransferAllowedExtensions, extensions, { extensions_path } );
  }

  // Away: the switch off is never; on, the timeout (5.x's own 10 without one); the timeout alone tells nothing.
  const QString away_on_path = lowered( QStringLiteral( "User/AutoAwayStatus" ) );
  const QString away_timeout_path = lowered( QStringLiteral( "User/UserAwayTimeout" ) );
  if( has( away_on_path ) && !bool5x( written.value( away_on_path ) ) )
    give( RcKeys::c_presenceAwayAfterMinutes, QStringLiteral( "0" ), { away_on_path } );
  else if( has( away_on_path ) && has( away_timeout_path ) )
    give( RcKeys::c_presenceAwayAfterMinutes, written.value( away_timeout_path ).toString().trimmed(), { away_on_path, away_timeout_path } );
  else if( has( away_on_path ) )
    give( RcKeys::c_presenceAwayAfterMinutes, QStringLiteral( "10" ), { away_on_path } );
  else if( has( away_timeout_path ) )
    alone( away_timeout_path, "User", "AutoAwayStatus" );

  // A key of this version written in the same file wins.
  for( auto it = translated.cbegin(); it != translated.cend(); ++it )
  {
    if( written.contains( it.key() ) )
    {
      for( const QString& path : sources.value( it.key() ) )
        legacy_lines[path].verdict = RcFileLine::Verdict::NewKeyWins;
      continue;
    }
    m_values.insert( it.key(), it.value() );
  }
}

bool RcFile::contains( const RcKey& key ) const
{
  return contains( key.path() );
}

QVariant RcFile::value( const RcKey& key ) const
{
  return value( key.path() );
}

bool RcFile::contains( const QString& path ) const
{
  return m_values.contains( lowered( path ) );
}

QVariant RcFile::value( const QString& path ) const
{
  return m_values.value( lowered( path ) );
}

QStringList RcFile::describedLines() const
{
  const auto bracketed = []( const QString& path ) {
    const qsizetype slash = path.lastIndexOf( QLatin1Char( '/' ) );
    return slash < 0 ? path : QLatin1Char( '[' ) + path.left( slash ) + QStringLiteral( "] " ) + path.mid( slash + 1 );
  };
  QStringList described;
  for( const RcFileLine& line : m_lines )
  {
    const QString path = line.section.isEmpty() ? line.key : line.section + QLatin1Char( '/' ) + line.key;
    const bool is_5x_key = line.verdict != RcFileLine::Verdict::Used && line.verdict != RcFileLine::Verdict::Unknown;
    QString verdict;
    switch( line.verdict )
    {
      case RcFileLine::Verdict::Used: verdict = QStringLiteral( "used" ); break;
      case RcFileLine::Verdict::UsedAs: verdict = QStringLiteral( "used as " ) + bracketed( line.otherKey ); break;
      case RcFileLine::Verdict::NewKeyWins: verdict = QStringLiteral( "not used, %1 wins" ).arg( bracketed( line.otherKey ) ); break;
      case RcFileLine::Verdict::NotUsedAlone: verdict = QStringLiteral( "not used without " ) + bracketed( line.otherKey ); break;
      case RcFileLine::Verdict::NotUsed: verdict = QStringLiteral( "not used by this version" ); break;
      case RcFileLine::Verdict::NoMeaning: verdict = QStringLiteral( "no meaning in this version" ); break;
      case RcFileLine::Verdict::Unknown: verdict = QStringLiteral( "unknown key" ); break;
    }
    described.append( QStringLiteral( "rc %1%2 %3=%4: %5" )
                        .arg( is_5x_key ? QStringLiteral( "(5.x) " ) : QString(),
                              line.section.isEmpty() ? QString() : QLatin1Char( '[' ) + line.section + QLatin1Char( ']' ),
                              line.key, saidValue( line, path ), verdict ) );
  }
  return described;
}

bool RcFile::holdsUnusedLegacyOption() const
{
  if( m_format != Format::Legacy5x )
    return false;
  for( const RcFileLine& line : m_lines )
  {
    if( line.verdict != RcFileLine::Verdict::NotUsed && line.verdict != RcFileLine::Verdict::NotUsedAlone && line.verdict != RcFileLine::Verdict::NoMeaning )
      continue;
    const LegacyRcKey* legacy_key = LegacyRcKeys::find( line.section, line.key );
    if( !legacy_key || !legacy_key->defaultValue || !sameLegacyValue( line.value, QString::fromLatin1( legacy_key->defaultValue ) ) )
      return true;
  }
  return false;
}

QString RcFile::formWords() const
{
  switch( m_format )
  {
    case Format::Missing: return QStringLiteral( "no file" );
    case Format::Legacy5x: return QStringLiteral( "a 5.x file" );
    case Format::Current:
      return m_formatVersion > 0 ? QStringLiteral( "format version %1" ).arg( m_formatVersion ) : QStringLiteral( "format version unreadable" );
  }
  return QString();
}
