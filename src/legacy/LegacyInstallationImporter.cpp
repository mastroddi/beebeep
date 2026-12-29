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

#include "LegacyInstallationImporter.h"
#include "WrittenAddress.h"
#include "CircleName.h"
#include "LegacyCodec.h"
#include "LegacyDirectory.h"
#include "LegacyFolderFile.h"
#include "LegacyUserColor.h"
#include "LocalIdentity.h"
#include "Log.h"
#include "LogText.h"
#include "PngImage.h"
#include "TextRules.h"
#if defined( Q_OS_WIN )
  #include "WindowsRegistryKey.h"
#endif

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSet>
#include <QHostAddress>
#include <QSettings>
#include <QStandardPaths>

#include <algorithm>
#include <cctype>
#include <memory>
#include <optional>
#include <utility>

namespace
{

constexpr QLatin1StringView c_settingsFileName( "beebeep.ini" );
constexpr QLatin1StringView c_rcFileName( "beebeep.rc" );
constexpr QLatin1StringView c_beehostsFileName( "beehosts.ini" );
constexpr QLatin1StringView c_savedChatsFileName( "beebeep.dat" );
constexpr QLatin1StringView c_documentsDataFolderName( "beebeep-data" );

#if defined( Q_OS_WIN )
/** The old client's own key, of this user: its organization and its program's name. */
constexpr QLatin1StringView c_registryKey( "Software\\MarcoMastroddiSW\\BeeBEEP" );
#endif

/** The first protocol version of the new generation: an old settings file announces less. */
constexpr int c_newGenerationProtocolVersion = 100;

/** Old `Settings` version from which user lists are base64 (`simpleEncrypt()`); older ones used a XOR this reader skips. */
constexpr int c_firstBase64SettingsVersion = 5;

constexpr int c_minimumUserRecordFields = 2;
constexpr int c_minimumGroupFields = 5;
constexpr QLatin1StringView c_favoriteMark( "*" );

const QByteArray c_pngSignature = QByteArrayLiteral( "\x89PNG\r\n\x1a\n" );
const QByteArray c_variantPrefix = QByteArrayLiteral( "@Variant(" );

void appendUnique( QStringList& list, const QString& folder )
{
  if( folder.isEmpty() )
    return;
  const QString clean = QDir::cleanPath( folder );
  if( !list.contains( clean ) )
    list.append( clean );
}

/** @brief The raw text of key in section, straight from the file: QSettings cannot hand back a value it failed to decode. */
QByteArray rawIniValue( const QString& file_path, const QByteArray& section, const QByteArray& key )
{
  QFile file( file_path );
  if( !file.open( QIODevice::ReadOnly ) )
    return QByteArray();

  const QByteArray section_header = '[' + section + ']';
  const QByteArray key_prefix = key + '=';
  bool in_section = false;
  while( !file.atEnd() )
  {
    const QByteArray line = file.readLine().trimmed();
    if( line.startsWith( '[' ) )
    {
      in_section = line == section_header;
      continue;
    }
    if( in_section && line.startsWith( key_prefix ) )
      return line.mid( key_prefix.size() );
  }
  return QByteArray();
}

/** @brief read() of the old settings already open; source says what they are. */
LegacyInstallation readSettings( const QSettings& settings, const LegacySettingsSource& source, bool rc_paths_trusted )
{
  LegacyInstallation installation;
  if( source.inSystemStore )
    qCInfo( lcNetwork ) << "LegacyInstallationImporter reads the old settings from" << qPrintable( source.settingsFilePath )
                        << "and the old chats and hosts from" << qPrintable( LogText::ownPath( source.dataFolderPath ) );
  installation.settingsFilePath = source.settingsFilePath;
  installation.dataFolderPath = source.dataFolderPath;
  installation.programVersion = settings.value( QStringLiteral( "Version/Program" ) ).toString();
  const int settings_version = settings.value( QStringLiteral( "Version/Settings" ), 0 ).toInt();
  installation.settingsVersion = settings_version;

  installation.userHash = settings.value( QStringLiteral( "User/LocalHash" ) ).toString().trimmed();
  installation.nickname = settings.value( QStringLiteral( "VCard/NickName" ) ).toString();
  installation.firstName = settings.value( QStringLiteral( "VCard/FirstName" ) ).toString();
  installation.lastName = settings.value( QStringLiteral( "VCard/LastName" ) ).toString();
  installation.birthday = settings.value( QStringLiteral( "VCard/Birthday" ) ).toDate();
  installation.email = settings.value( QStringLiteral( "VCard/Email" ) ).toString();
  installation.phoneNumber = settings.value( QStringLiteral( "VCard/Phone" ) ).toString();
  installation.info = settings.value( QStringLiteral( "VCard/Info" ) ).toString();
  if( !source.inSystemStore )
    installation.photoPng = LegacyInstallationImporter::photoFromIniVariant( LegacyInstallationImporter::unescapeIniValue( rawIniValue( source.settingsFilePath, QByteArrayLiteral( "VCard" ), QByteArrayLiteral( "Photo" ) ) ) );
  else if( settings.contains( QStringLiteral( "VCard/Photo" ) ) )
    qCInfo( lcNetwork ) << "LegacyInstallationImporter leaves the old profile photo in" << qPrintable( source.settingsFilePath ) << "-- it is read only from a beebeep.ini";

  if( installation.nickname.trimmed().isEmpty() )
    installation.nickname = settings.value( QStringLiteral( "User/LocalName" ) ).toString();
  installation.color = settings.value( QStringLiteral( "User/LocalColor" ) ).toString();

  const QString saved_users = settings.value( QStringLiteral( "User/List" ) ).toString();
  if( !saved_users.isEmpty() && settings_version < c_firstBase64SettingsVersion )
  {
    qCWarning( lcNetwork ) << "LegacyInstallationImporter skips the contacts of" << qPrintable( LogText::ownPath( source.settingsFilePath ) ) << "-- settings version" << settings_version << "is too old";
  }
  else if( !saved_users.isEmpty() )
  {
    const QStringList records = QString::fromUtf8( QByteArray::fromBase64( saved_users.toLatin1() ) ).split( QLatin1Char( '\n' ), Qt::SkipEmptyParts );
    for( const QString& record : records )
    {
      const std::optional<LegacyInstallationUser> user = LegacyInstallationImporter::parseUserRecord( record );
      if( user.has_value() )
        installation.users.append( user.value() );
    }
  }

  const QStringList refused_chats = settings.value( QStringLiteral( "User/RefusedChats" ) ).toStringList();
  for( const QString& refused_chat : refused_chats )
  {
    const QStringList fields = refused_chat.split( LegacyCodec::c_subFieldSeparator );
    if( fields.size() < 2 || fields.at( 1 ).isEmpty() )
      continue;
    LegacyGroupRecord refused;
    refused.privateId = fields.at( 1 );
    refused.hasLeft = true;
    installation.refusedGroups.append( refused );
  }

  // Written by the old Settings::save() as a Qt 5 @Variant(QVariantMap):
  // QVariantMap and QString keep their type ids in Qt 6, so QSettings reads it.
  installation.presetMessages = LegacyInstallationImporter::presetMessagesFrom( settings.value( QStringLiteral( "User/PresetMessages" ) ).toMap() );

  // The old Settings::load() read it from [Gui], native separators and all.
  installation.downloadFolderPath = QDir::fromNativeSeparators( settings.value( QStringLiteral( "Gui/DownloadDirectory" ) ).toString().trimmed() );
  installation.beepFilePath = QDir::fromNativeSeparators( settings.value( QStringLiteral( "Gui/BeepFilePath" ) ).toString().trimmed() );

  const QStringList silenced = settings.value( QStringLiteral( "Group/Silenced" ) ).toStringList();
  const QStringList saved_groups = settings.value( QStringLiteral( "Group/List" ) ).toStringList();
  for( const QString& saved_group : saved_groups )
  {
    std::optional<LegacyInstallationGroup> group = LegacyInstallationImporter::parseGroup( saved_group );
    if( !group.has_value() )
      continue;
    group->isSilenced = silenced.contains( group->privateId );
    installation.groups.append( group.value() );
  }

  // As the old Settings::commonValue(): the rc's value when it sets the key.
  std::optional<QSettings> rc;
  if( !source.rcFilePath.isEmpty() && QFileInfo( source.rcFilePath ).isFile() )
  {
    rc.emplace( source.rcFilePath, QSettings::IniFormat );
    installation.rcFilePath = QFileInfo( source.rcFilePath ).absoluteFilePath();
  }
  const auto common_value = [ &rc, &settings ]( const QString& key ) { return rc && rc->contains( key ) ? rc->value( key ) : settings.value( key ); };
  installation.workgroups = common_value( QStringLiteral( "Network/Workgroups" ) ).toStringList();
  installation.acceptsOnlyFromWorkgroups = common_value( QStringLiteral( "Network/AcceptConnectionsOnlyFromWorkgroups" ) ).toBool();
  installation.showsUsersInWorkgroups = common_value( QStringLiteral( "Gui/ShowUsersInWorkgroups" ) ).toBool();
  // Only the rc ever set it (old Settings::loadRcFile()).
  if( rc && rc_paths_trusted )
    installation.backupFolderPath = QDir::fromNativeSeparators( rc->value( QStringLiteral( "BeeBEEP/BackupFolderPath" ) ).toString().trimmed() );
  else if( rc && rc->contains( QStringLiteral( "BeeBEEP/BackupFolderPath" ) ) )
    qCWarning( lcNetwork ) << "LegacyInstallationImporter ignores BackupFolderPath in the beebeep.rc of a folder that is not this machine's installation";

  const QDir data_folder( installation.dataFolderPath );
  // A regular file of the folder itself: a link to a file elsewhere would be copied into the data folder.
  if( LegacyFolderFile::isRegularFileInside( data_folder.absoluteFilePath( c_beehostsFileName ), installation.dataFolderPath ) )
    installation.beehostsFilePath = data_folder.absoluteFilePath( c_beehostsFileName );
  if( data_folder.exists( c_savedChatsFileName ) )
    installation.savedChatsFilePath = data_folder.absoluteFilePath( c_savedChatsFileName );
  return installation;
}

} // anonymous namespace


LegacyInstallationLocations LegacyInstallationImporter::defaultLocations()
{
  LegacyInstallationLocations locations;
  locations.applicationDir = QCoreApplication::applicationDirPath();
  // The new client runs under the same organization and application names as the old one.
  locations.standardDataFolder = QStandardPaths::writableLocation( QStandardPaths::AppDataLocation );
  locations.documentsFolder = QStandardPaths::writableLocation( QStandardPaths::DocumentsLocation );
  locations.accountName = LocalIdentity::detectOsAccount().accountName;
  locations.downloadsFolder = QStandardPaths::writableLocation( QStandardPaths::DownloadLocation );
  locations.systemStoreDataFolder = locations.standardDataFolder;

#if defined( Q_OS_WIN )
  const QString program_files = qEnvironmentVariable( "ProgramFiles", QStringLiteral( "C:/Program Files" ) );
  const QString program_files_x86 = qEnvironmentVariable( "ProgramFiles(x86)", QStringLiteral( "C:/Program Files (x86)" ) );
  locations.installDirs = { program_files + QStringLiteral( "/BeeBEEP" ), program_files_x86 + QStringLiteral( "/BeeBEEP" ) };
  // **The whole path, not the two names**: with the names QSettings also looks in the keys above and in those of the whole machine.
  locations.openSystemStore = []() { return WindowsRegistryKey::openToRead( QStringLiteral( "HKEY_CURRENT_USER\\" ) + QString( c_registryKey ) ); };
#elif defined( Q_OS_MACOS )
  locations.installDirs = { QStringLiteral( "/Applications/BeeBEEP.app/Contents/MacOS" ) };
#else
  // The folders the old client itself searched for its beebeep.rc (old Settings::resourceFolders()).
  locations.installDirs = { QStringLiteral( "/etc/beebeep" ), QStringLiteral( "/usr/local/etc/beebeep" ),
                            QStringLiteral( "/usr/lib/beebeep" ), QStringLiteral( "/usr/local/lib/beebeep" ) };
#endif
  return locations;
}

LegacyInstallationLocations LegacyInstallationImporter::locationsForFolder( const QString& folder, const LegacyInstallationLocations& own_locations )
{
  LegacyInstallationLocations locations;
  locations.applicationDir = folder;
  locations.accountName = own_locations.accountName;
  const auto same_folder = []( const QString& a, const QString& b )
  {
#if defined( Q_OS_WIN )
    const Qt::CaseSensitivity case_sensitivity = Qt::CaseInsensitive;
#else
    const Qt::CaseSensitivity case_sensitivity = Qt::CaseSensitive;
#endif
    return !a.isEmpty() && !b.isEmpty()
        && QDir::cleanPath( QDir::fromNativeSeparators( a ) ).compare( QDir::cleanPath( QDir::fromNativeSeparators( b ) ), case_sensitivity ) == 0;
  };
  locations.rcPathsTrusted = same_folder( folder, own_locations.applicationDir )
                          || std::any_of( own_locations.installDirs.cbegin(), own_locations.installDirs.cend(),
                                          [ & ]( const QString& install_dir ) { return same_folder( folder, install_dir ); } );
  locations.openSystemStore = own_locations.openSystemStore;
  locations.systemStoreDataFolder = own_locations.systemStoreDataFolder;
  locations.systemStoreNeedsRc = !same_folder( folder, own_locations.standardDataFolder );
  return locations;
}

QStringList LegacyInstallationImporter::dataFoldersFromRcFile( const QString& rc_file_path, const LegacyInstallationLocations& locations )
{
  QStringList folders;
  if( !QFileInfo::exists( rc_file_path ) )
    return folders;

  QSettings rc( rc_file_path, QSettings::IniFormat );
  rc.beginGroup( QStringLiteral( "BeeBEEP" ) );
  QString data_folder_path = rc.value( QStringLiteral( "DataFolderPath" ) ).toString();
  const bool in_user_application_folder = rc.value( QStringLiteral( "SaveDataInUserApplicationFolder" ), false ).toBool();
  const bool in_documents_folder = rc.value( QStringLiteral( "SaveDataInDocumentsFolder" ), false ).toBool();
  const bool add_account_name = rc.value( QStringLiteral( "AddAccountNameToDataFolder" ), false ).toBool();
  const bool add_nickname = rc.value( QStringLiteral( "AddNicknameToDataFolder" ), false ).toBool();
  rc.endGroup();

  // A folder handed over names no folder elsewhere: the key said, never its value (a host's name).
  if( !locations.rcPathsTrusted && !data_folder_path.isEmpty() )
  {
    qCWarning( lcNetwork ) << "LegacyInstallationImporter ignores DataFolderPath in the beebeep.rc of a folder that is not this machine's installation";
    data_folder_path.clear();
  }

  // Old Settings::searchDataFolder(), minus the writability probe: both of its outcomes are candidates anyway.
  QString root;
  if( !data_folder_path.isEmpty() )
    root = data_folder_path;
  else if( in_user_application_folder )
    root = locations.standardDataFolder;
  else if( in_documents_folder )
    root = locations.documentsFolder;
  else if( !add_account_name && !add_nickname )
    return folders;
  else
    root = QFileInfo( rc_file_path ).absolutePath();

  QString folder = root;
  if( add_account_name || in_documents_folder )
    folder = root + QLatin1Char( '/' ) + ( add_account_name ? locations.accountName : QString( c_documentsDataFolderName ) );
  appendUnique( folders, folder );

  // The nickname subfolder is only known to the old client: look one level down.
  if( add_nickname )
  {
    const QFileInfoList subfolders = QDir( folder ).entryInfoList( QDir::Dirs | QDir::NoDotAndDotDot );
    for( const QFileInfo& subfolder : subfolders )
      appendUnique( folders, subfolder.absoluteFilePath() );
  }
  return folders;
}

QStringList LegacyInstallationImporter::candidateDataFolders( const LegacyInstallationLocations& locations )
{
  QStringList folders;
  appendUnique( folders, locations.applicationDir );

  QStringList rc_dirs;
  appendUnique( rc_dirs, locations.applicationDir );
  for( const QString& install_dir : locations.installDirs )
    appendUnique( rc_dirs, install_dir );
  for( const QString& rc_dir : std::as_const( rc_dirs ) )
  {
    for( const QString& folder : dataFoldersFromRcFile( rc_dir + QLatin1Char( '/' ) + c_rcFileName, locations ) )
      appendUnique( folders, folder );
  }

  appendUnique( folders, locations.standardDataFolder );
  if( !locations.documentsFolder.isEmpty() )
    appendUnique( folders, locations.documentsFolder + QLatin1Char( '/' ) + c_documentsDataFolderName );
  return folders;
}

bool LegacyInstallationImporter::isLegacySettingsFile( const QString& settings_file_path )
{
  if( !QFileInfo( settings_file_path ).isFile() )
    return false;

  return areLegacySettings( QSettings( settings_file_path, QSettings::IniFormat ) );
}

bool LegacyInstallationImporter::areLegacySettings( const QSettings& settings )
{
  bool protocol_ok = false;
  const int protocol = settings.value( QStringLiteral( "Version/Proto" ) ).toInt( &protocol_ok );
  return !settings.value( QStringLiteral( "Version/Program" ) ).toString().isEmpty() && protocol_ok && protocol < c_newGenerationProtocolVersion;
}

QString LegacyInstallationImporter::findRcFile( const LegacyInstallationLocations& locations, const QString& data_folder )
{
  // Old Settings::resourceFolders(): the executable's folder, the data
  // folder, then the system's.
  QStringList rc_dirs;
  appendUnique( rc_dirs, locations.applicationDir );
  appendUnique( rc_dirs, data_folder );
  for( const QString& install_dir : locations.installDirs )
    appendUnique( rc_dirs, install_dir );
  for( const QString& rc_dir : std::as_const( rc_dirs ) )
  {
    const QString rc_file_path = rc_dir + QLatin1Char( '/' ) + c_rcFileName;
    if( QFileInfo( rc_file_path ).isFile() )
      return rc_file_path;
  }
  return QString();
}

QString LegacyInstallationImporter::findSettingsFile( const LegacyInstallationLocations& locations )
{
  for( const QString& folder : candidateDataFolders( locations ) )
  {
    const QString settings_file_path = folder + QLatin1Char( '/' ) + c_settingsFileName;
    if( isLegacySettingsFile( settings_file_path ) )
      return settings_file_path;
  }
  return QString();
}

bool LegacyInstallationImporter::keepsSettingsInSystemStore( const QString& rc_file_path )
{
  if( rc_file_path.isEmpty() || !QFileInfo( rc_file_path ).isFile() )
    return false;
  const QSettings rc( rc_file_path, QSettings::IniFormat );
  return !rc.value( QStringLiteral( "BeeBEEP/UseConfigurationFileIni" ), true ).toBool();
}

LegacySettingsSource LegacyInstallationImporter::findSettings( const LegacyInstallationLocations& locations )
{
  const QString rc_file_path = findRcFile( locations, locations.standardDataFolder );
  const bool rc_names_store = keepsSettingsInSystemStore( rc_file_path );
  const std::unique_ptr<QSettings> store = locations.openSystemStore ? locations.openSystemStore() : nullptr;
  const bool store_holds_settings = store && areLegacySettings( *store );

  const auto from_store = [ & ]()
  {
    LegacySettingsSource source;
    source.inSystemStore = true;
    source.settingsFilePath = store->fileName();
    source.rcFilePath = rc_file_path;
    // The old files stayed in the data folder, with no ini there to mark it:
    // the saved chats do, then the hosts, which may also lie beside a program.
    QStringList folders = candidateDataFolders( locations );
    appendUnique( folders, locations.systemStoreDataFolder );
    source.dataFolderPath = locations.systemStoreDataFolder;
    for( const QLatin1StringView file_name : { c_savedChatsFileName, c_beehostsFileName } )
    {
      const auto holds_file = [ file_name ]( const QString& folder ) { return QFileInfo( folder + QLatin1Char( '/' ) + file_name ).isFile(); };
      const auto it = std::find_if( folders.cbegin(), folders.cend(), holds_file );
      if( it == folders.cend() )
        continue;
      source.dataFolderPath = *it;
      break;
    }
    return source;
  };

  if( rc_names_store && locations.rcPathsTrusted && store_holds_settings )
    return from_store();
  if( rc_names_store && !store_holds_settings )
    qCWarning( lcNetwork ) << "LegacyInstallationImporter found" << qPrintable( LogText::ownPath( rc_file_path ) )
                           << ( locations.openSystemStore ? "keeping the old settings in the system store, but none are there: looking for a beebeep.ini"
                                      : "keeping the old settings in the system store, which is read only on Windows: looking for a beebeep.ini" );

  const QString settings_file_path = findSettingsFile( locations );
  if( !settings_file_path.isEmpty() )
  {
    if( store_holds_settings )
      qCInfo( lcNetwork ) << "LegacyInstallationImporter reads" << qPrintable( LogText::ownPath( settings_file_path ) ) << "and leaves the old settings also in" << qPrintable( store->fileName() );
    LegacySettingsSource source;
    source.settingsFilePath = settings_file_path;
    source.dataFolderPath = QFileInfo( settings_file_path ).absolutePath();
    source.rcFilePath = findRcFile( locations, source.dataFolderPath );
    return source;
  }

  if( store_holds_settings && ( rc_names_store || !locations.systemStoreNeedsRc ) )
    return from_store();
  return LegacySettingsSource();
}

QList<PresetMessage> LegacyInstallationImporter::presetMessagesFrom( const QVariantMap& saved_presets )
{
  QList<PresetMessage> presets;
  for( auto it = saved_presets.cbegin(); it != saved_presets.cend(); ++it )
  {
    const QString text = it.value().toString();
    if( text.trimmed().isEmpty() )
      continue;

    PresetMessage preset;
    preset.text = text;
    if( it.key() != text )
      preset.name = TextRules::truncateAt( it.key().simplified(), TextRules::c_maxPresetMessageNameLength ).trimmed();
    presets.append( preset );
  }

  std::stable_sort( presets.begin(), presets.end(), []( const PresetMessage& a, const PresetMessage& b )
  {
    return a.label().localeAwareCompare( b.label() ) < 0;
  } );
  return presets;
}

std::optional<LegacyInstallationUser> LegacyInstallationImporter::parseUserRecord( const QString& saved_record )
{
  QStringList fields = saved_record.split( LegacyCodec::c_subFieldSeparator );
  if( fields.size() < c_minimumUserRecordFields )
    return std::nullopt;

  // Old loadUserRecord(): every field after the address is optional, in this order.
  auto take = [ &fields ]() { return fields.isEmpty() ? QString() : fields.takeFirst(); };
  const QHostAddress host_address = WrittenAddress::read( take() );
  bool port_ok = false;
  const int port = take().toInt( &port_ok );
  if( host_address.isNull() || !port_ok || port < 1 || port > 65535 )
    return std::nullopt;

  LegacyInstallationUser user;
  user.networkAddress = NetworkAddress( host_address, static_cast<quint16>( port ) );
  (void)take(); // the address "info"
  user.record.nickname = take();
  user.record.accountName = take();
  user.isFavorite = take() == c_favoriteMark;
  user.color = take();
  user.record.userHash = take();
  user.record.domainName = take();
  user.lastConnection = QDateTime::fromString( take(), Qt::ISODate );
  user.birthday = QDate::fromString( take(), Qt::ISODate );
  user.firstName = take();
  user.lastName = take();
  user.email = take();
  user.phoneNumber = take();
  user.hostName = take();
  return user;
}

std::optional<LegacyInstallationGroup> LegacyInstallationImporter::parseGroup( const QString& saved_group )
{
  QStringList fields = saved_group.split( LegacyCodec::c_subFieldSeparator );
  if( fields.size() < c_minimumGroupFields )
    return std::nullopt;

  LegacyInstallationGroup group;
  group.name = fields.takeFirst();
  group.privateId = fields.takeFirst();
  bool count_ok = false;
  const int member_count = fields.takeFirst().toInt( &count_ok );
  if( !count_ok || member_count < 0 || group.privateId.isEmpty() )
    return std::nullopt;

  // Old loadGroup(): 5 fields per member (nickname, account, hash, domain,
  // a spare one) when there is room for more than 2, else the older 2.
  const bool with_extra_fields = fields.size() > static_cast<qsizetype>( member_count ) * 2; // wide: the count is the file's to write
  for( int i = 0; i < member_count && fields.size() >= 2; ++i )
  {
    LegacyUserRecord member;
    QString nickname = fields.takeFirst();
    // Old User::nameFromPath(): an even older format saved "nickname@host:port".
    if( nickname.contains( QLatin1Char( '@' ) ) )
    {
      QStringList parts = nickname.split( QLatin1Char( '@' ) );
      if( parts.size() > 2 )
        parts.removeLast();
      nickname = parts.size() > 2 ? parts.join( QLatin1Char( '@' ) ) : parts.first();
    }
    member.nickname = nickname;
    member.accountName = fields.takeFirst();
    if( with_extra_fields )
    {
      member.userHash = fields.isEmpty() ? QString() : fields.takeFirst();
      member.domainName = fields.isEmpty() ? QString() : fields.takeFirst();
      if( !fields.isEmpty() )
        fields.takeFirst();
    }
    group.members.append( member );
  }

  if( !fields.isEmpty() )
    group.lastModified = QDateTime::fromString( fields.takeFirst(), Qt::ISODate );
  return group;
}

QByteArray LegacyInstallationImporter::unescapeIniValue( const QByteArray& raw_value )
{
  // Qt's own iniUnescapedStringList(), for the single-value case.
  QByteArray value;
  const qsizetype size = raw_value.size();
  qsizetype i = 0;
  while( i < size )
  {
    const char ch = raw_value.at( i );
    if( ch == '"' )
    {
      ++i;
      continue;
    }
    if( ch != '\\' || i + 1 >= size )
    {
      value.append( ch );
      ++i;
      continue;
    }

    const char escaped = raw_value.at( i + 1 );
    i += 2;
    switch( escaped )
    {
    case 'a': value.append( '\a' ); break;
    case 'b': value.append( '\b' ); break;
    case 'f': value.append( '\f' ); break;
    case 'n': value.append( '\n' ); break;
    case 'r': value.append( '\r' ); break;
    case 't': value.append( '\t' ); break;
    case 'v': value.append( '\v' ); break;
    case 'x':
    {
      int code = 0;
      while( i < size && isxdigit( static_cast<unsigned char>( raw_value.at( i ) ) ) )
      {
        code = code * 16 + QByteArray( 1, raw_value.at( i ) ).toInt( nullptr, 16 );
        ++i;
      }
      value.append( static_cast<char>( code & 0xff ) );
      break;
    }
    default:
      if( escaped >= '0' && escaped <= '7' )
      {
        int code = escaped - '0';
        while( i < size && raw_value.at( i ) >= '0' && raw_value.at( i ) <= '7' )
        {
          code = code * 8 + ( raw_value.at( i ) - '0' );
          ++i;
        }
        value.append( static_cast<char>( code & 0xff ) );
      }
      else
      {
        value.append( escaped ); // \" \' \\ \? and anything unknown
      }
      break;
    }
  }
  return value;
}

QByteArray LegacyInstallationImporter::photoFromIniVariant( const QByteArray& unescaped_value )
{
  if( !unescaped_value.startsWith( c_variantPrefix ) )
    return QByteArray();

  const qsizetype png_start = unescaped_value.indexOf( c_pngSignature );
  if( png_start < 0 )
    return QByteArray();

  const QByteArray png = PngImage::untilEnd( unescaped_value.mid( png_start ) );
  return PngImage::isAcceptableAvatar( png ) ? png : QByteArray();
}

LegacyInstallation LegacyInstallationImporter::read( const QString& settings_file_path, bool* ok, const QString& rc_file_path, bool rc_paths_trusted )
{
  const bool is_legacy = isLegacySettingsFile( settings_file_path );
  if( ok )
    *ok = is_legacy;
  if( !is_legacy )
    return LegacyInstallation();

  LegacySettingsSource source;
  source.settingsFilePath = QFileInfo( settings_file_path ).absoluteFilePath();
  source.dataFolderPath = QFileInfo( settings_file_path ).absolutePath();
  source.rcFilePath = rc_file_path;
  return readSettings( QSettings( settings_file_path, QSettings::IniFormat ), source, rc_paths_trusted );
}

LegacyInstallation LegacyInstallationImporter::read( const LegacySettingsSource& source, const LegacyInstallationLocations& locations, bool* ok )
{
  if( !source.inSystemStore )
    return read( source.settingsFilePath, ok, source.rcFilePath, locations.rcPathsTrusted );

  const std::unique_ptr<QSettings> store = locations.openSystemStore ? locations.openSystemStore() : nullptr;
  const bool is_legacy = store && areLegacySettings( *store );
  if( ok )
    *ok = is_legacy;
  return is_legacy ? readSettings( *store, source, locations.rcPathsTrusted ) : LegacyInstallation();
}

void LegacyInstallationImporter::readIdentityFacts( const LegacyInstallation& installation, const LocalIdentity::OsAccountInfo& account, LegacyIdentityFacts& facts )
{
  facts.userHash = LegacyDirectory::uuidFromHash( installation.userHash ).isNull() ? installation.userHash : QString();

  const QUuid own_account_uuid = LocalIdentity::deriveFromAccountAndDomain( account.accountName, account.domainName );
  QList<LegacyUserRecord> records;
  for( const LegacyInstallationUser& user : installation.users )
  {
    records.append( user.record );
    const QString hash = user.record.userHash.trimmed();
    if( !hash.isEmpty() && hash != facts.userHash && !own_account_uuid.isNull()
        && LocalIdentity::deriveFromAccountAndDomain( user.record.accountName, user.record.domainName ) == own_account_uuid )
      facts.isOwnAccountShared = true;
  }
  facts.hasSharedAccounts = facts.isOwnAccountShared || !LegacyDirectory::accountsOfSeveralInstallations( records ).isEmpty();
}

QString LegacyInstallationImporter::downloadFolderToImport( const QString& old_download_folder, const QString& system_downloads_folder )
{
  if( old_download_folder.trimmed().isEmpty() )
    return QString();
  const QString old_folder = QDir::cleanPath( QDir::fromNativeSeparators( old_download_folder.trimmed() ) );
  if( !QFileInfo( old_folder ).isDir() )
    return QString();
  if( !system_downloads_folder.isEmpty() && old_folder == QDir::cleanPath( QDir::fromNativeSeparators( system_downloads_folder ) ) )
    return QString();
  return old_folder;
}

LegacyImport LegacyInstallationImporter::toImport( const LegacyInstallation& installation, const QUuid& local_uuid, bool own_installation )
{
  LegacyDirectory nothing_known;
  nothing_known.setLocalUser( local_uuid, installation.nickname, own_installation ? installation.userHash : QString() );
  return toImport( installation, local_uuid, own_installation, nothing_known );
}

LegacyImport LegacyInstallationImporter::toImport( const LegacyInstallation& installation, const QUuid& local_uuid, bool own_installation, LegacyDirectory& directory )
{
  LegacyImport import;
  QSet<QUuid> imported_users;

  QSet<QString> refused_ids;
  for( const LegacyGroupRecord& refused : installation.refusedGroups )
    refused_ids.insert( refused.privateId );
  // The groups created here, whose members come as contacts: neither one left there, nor one of the new client.
  const auto is_brought = [ &refused_ids ]( const LegacyInstallationGroup& group )
  {
    return !LegacyDirectory::groupUuidCandidate( group.privateId ).isNull() && !refused_ids.contains( group.privateId )
           && LegacyDirectory::uuidFromHash( group.privateId ).isNull();
  };

  // Everybody the file names, asked at once: two hashes under one account anywhere in it are two people.
  QList<LegacyUserRecord> records;
  for( const LegacyInstallationUser& user : installation.users )
    records.append( user.record );
  for( const LegacyInstallationGroup& group : installation.groups )
  {
    if( is_brought( group ) )
      records.append( group.members );
  }
  const QList<QUuid> record_uuids = directory.importUsers( records );
  qsizetype next_record = 0;

  auto add_user = [ & ]( const LegacyUserRecord& record, const LegacyInstallationUser* details ) -> QUuid
  {
    const QUuid user_uuid = record_uuids.at( next_record++ );
    if( details && !user_uuid.isNull() && user_uuid != local_uuid && imported_users.contains( user_uuid ) )
      import.contactsMerged.append( TextRules::cleanName( record.nickname ) );
    if( user_uuid.isNull() || user_uuid == local_uuid || imported_users.contains( user_uuid ) )
      return user_uuid;
    imported_users.insert( user_uuid );

    // **Never a 6.x identity**: a hash that is a uuid is a user of the new
    // client seen through a 5.x. A file -- maybe handed over by someone
    // else -- must not give a real user a name, an address or a profile of
    // its choosing: the bridge's record only, never linked to an archive;
    // the user brings their own on first contact.
    if( !LegacyDirectory::uuidFromHash( record.userHash ).isNull() )
    {
      LegacyUserRecord directory_record = record;
      directory_record.uuid = user_uuid;
      directory_record.isNewGeneration = true;
      import.directoryUsers.append( directory_record );
      return user_uuid;
    }

    User user( ID_INVALID, user_uuid );
    UserProfile profile;
    // **As a peer's name is taken from the wire**: each candidate cleaned
    // (forbidden characters, bidi overrides included, gone; whitespace
    // collapsed; cut to the name's limits), the first one left non-empty
    // wins, else the uuid's stand-in -- stable across starts. The 5.x
    // stored peers' nicknames as they came, with no limit.
    QString display_name = TextRules::cleanName( record.nickname );
    if( display_name.isEmpty() && details )
      display_name = TextRules::cleanName( QStringLiteral( "%1 %2" ).arg( details->firstName, details->lastName ) );
    if( display_name.isEmpty() )
      display_name = TextRules::cleanName( record.accountName );
    profile.setDisplayName( TextRules::nameOrFallback( display_name, user_uuid ) );
    // **The other fields only from this machine's own installation**: from a
    // folder handed over, a colleague's e-mail or phone, or where to reach
    // them, would be someone else's word; the cleaned name only.
    if( details && own_installation )
    {
      profile.setColor( LegacyUserColor::shown( details->color, user_uuid ) );
      profile.setFirstName( details->firstName );
      profile.setLastName( details->lastName );
      profile.setEmail( details->email );
      profile.setPhoneNumber( details->phoneNumber );
      profile.setBirthDate( details->birthday );
      user.setFavorite( details->isFavorite );
      user.setLastConnection( details->lastConnection );

      if( details->networkAddress.isHostAddressValid() && details->networkAddress.isHostPortValid() )
      {
        KnownAddress address;
        address.userUuid = user_uuid;
        address.networkAddress = details->networkAddress;
        address.lastConnectedAt = details->lastConnection;
        import.directoryAddresses.append( address );
      }
    }
    user.setProfile( TextRules::cleanProfile( profile ) ); // every other field to its own limit, as the profile's decode
    import.users.append( user );

    LegacyUserRecord directory_record = record;
    directory_record.uuid = user_uuid;
    import.directoryUsers.append( directory_record );
    return user_uuid;
  };

  for( const LegacyInstallationUser& user : installation.users )
    add_user( user.record, &user );

  for( const LegacyGroupRecord& refused : installation.refusedGroups )
  {
    LegacyGroupRecord record = refused;
    record.uuid = LegacyDirectory::groupUuidCandidate( refused.privateId );
    record.hasLeft = true;
    if( record.uuid.isNull() )
      continue;
    import.directoryGroups.append( record );
  }

  for( const LegacyInstallationGroup& group : installation.groups )
  {
    const QUuid group_uuid = LegacyDirectory::groupUuidCandidate( group.privateId );
    if( group_uuid.isNull() || refused_ids.contains( group.privateId ) )
      continue;

    // **Never a 6.x group**: an id that is a uuid is a group of the new client
    // shown to 5.x peers. Adopted here, its members all admins, it would hold
    // that group's uuid against its real admins' invitation for ever: the
    // bridge's record only, its archive unlinked.
    if( !is_brought( group ) )
    {
      LegacyGroupRecord record;
      record.uuid = group_uuid;
      record.privateId = group.privateId;
      import.directoryGroups.append( record );
      continue;
    }

    QList<QUuid> members{ local_uuid };
    for( const LegacyUserRecord& member : group.members )
    {
      const QUuid member_uuid = add_user( member, nullptr );
      if( !member_uuid.isNull() && !members.contains( member_uuid ) )
        members.append( member_uuid );
    }

    // As the group's decode: the name shown cleaned, the name as it came kept as the signed one (an empty
    // name shows as GroupPayload::name()'s stand-in).
    GroupPayload payload;
    payload.setUuid( group_uuid );
    const QString cleaned_name = TextRules::cleanName( group.name );
    payload.setName( cleaned_name );
    if( cleaned_name != group.name )
      payload.setSignedName( group.name );
    payload.setNameLastModified( group.lastModified );
    payload.setMemberUuids( members );
    payload.setMembersLastModified( group.lastModified );
    payload.setAdminUuids( members );
    payload.setAdminsLastModified( group.lastModified );
    import.groups.append( payload );

    LegacyGroupRecord record;
    record.uuid = group_uuid;
    record.privateId = group.privateId;
    import.directoryGroups.append( record );
  }

  import.localProfile.setDisplayName( installation.nickname.trimmed() );
  // The rest of the profile, and the photo, only from this machine's own installation: never someone else's.
  if( own_installation )
  {
    import.localProfile.setFirstName( installation.firstName );
    import.localProfile.setLastName( installation.lastName );
    import.localProfile.setEmail( installation.email );
    import.localProfile.setPhoneNumber( installation.phoneNumber );
    import.localProfile.setInfo( installation.info );
    import.localProfile.setBirthDate( installation.birthday );
    // An untouched 5.x colour (black, or white) is not ours to keep: the BeeBEEP 6 one stays.
    if( !LegacyUserColor::isBlackOrWhite( installation.color ) )
      import.localProfile.setColor( installation.color );
    import.localAvatarPng = installation.photoPng;
  }
  import.localProfile = TextRules::cleanProfile( import.localProfile ); // only the empty fields are filled, each to its own limit
  import.beehostsFilePath = installation.beehostsFilePath;

  for( const QString& workgroup : installation.workgroups )
  {
    if( workgroup.trimmed().isEmpty() )
      continue;
    if( !installation.acceptsOnlyFromWorkgroups )
    {
      import.workgroupsLeftOut.append( workgroup.trimmed() );
      continue;
    }
    CircleRefusal refusal = CircleRefusal::None;
    const CircleName fitted = CircleName::fitted( workgroup, &refusal );
    if( refusal == CircleRefusal::None )
      refusal = import.circles.add( fitted.text() );
    if( refusal == CircleRefusal::AlreadyListed )
      continue; // two spellings of one circle there: one is enough here
    if( refusal != CircleRefusal::None )
      import.circlesRefused.append( workgroup.trimmed() );
    else if( fitted.key() != CircleName::keyOf( workgroup ) )
      import.circlesShortened.append( workgroup.trimmed() );
  }
  import.groupUsersByCircle = installation.showsUsersInWorkgroups;
  return import;
}
