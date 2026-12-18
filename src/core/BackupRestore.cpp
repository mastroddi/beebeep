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

#include "BackupRestore.h"
#include "BackupCopies.h"
#include "BackupFileFailure.h"
#include "BackupFileFormat.h"
#include "BackupFileReader.h"
#include "BackupSettingsPayload.h"
#include "DatabaseConnection.h"
#include "DatabaseMain.h"
#include "DiskSpace.h"
#include "DiskSync.h"
#include "EncryptedFileSecretStore.h"
#include "KeepMessagesHold.h"
#include "LocalUserStore.h"
#include "Log.h"
#include "LogText.h"
#include "SecretBytes.h"
#include "SetAsideEntry.h"
#include "SettingsPortability.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QSettings>
#include <QSqlQuery>

#include <cstring>

namespace
{

/** The largest settings or secrets entry read: ours are kilobytes; the secrets' own bounds (256 values of 64 KiB) fit with room. */
constexpr quint64 c_maxKeysEntryBytes = 32 * 1024 * 1024;

/** The reader's failure as the restore's result. */
BackupRestoreResult resultOf( BackupFileFailure failure )
{
  switch( failure )
  {
  case BackupFileFailure::None:
    return BackupRestoreResult::Done;
  case BackupFileFailure::NewerFormat:
    return BackupRestoreResult::NewerBuild;
  case BackupFileFailure::WrongPassword:
    return BackupRestoreResult::WrongPassword;
  case BackupFileFailure::NotABackup:
  case BackupFileFailure::Damaged:
    break;
  }
  return BackupRestoreResult::Damaged;
}

[[nodiscard]] bool isDatabase( BackupEntryKind kind ) noexcept
{
  return kind == BackupEntryKind::MainDatabase || kind == BackupEntryKind::CacheDatabase || kind == BackupEntryKind::LegacyDatabase;
}

const QString c_markerName = QStringLiteral( "restore-in-progress" );
const QString c_markerHeader = QStringLiteral( "BeeBEEP restore 1" );
const QString c_secretsName = QStringLiteral( "beebeep.secrets" );
/** What a database leaves beside it once opened: removed with a file (c) put in place. */
const QStringList c_journalSuffixes = { QString(), QStringLiteral( "-wal" ), QStringLiteral( "-shm" ), QStringLiteral( "-journal" ) };

/** Where a restore is: written before (b) and before (c); "undone" once a failed (c) was put back. */
struct Marker
{
  QString state;       /**< "moving", "installing" or "undone". */
  QDateTime when;      /**< The set-aside entry's moment, to the second: finds the entry when (b) did not get to name it. */
  QString entry;       /**< The set-aside entry, once (b) made it; empty when there was nothing to set aside. */
  QStringList installed; /**< The files (c) puts in place, by their live names. */
  QStringList aside;     /**< Every file (b) puts in the entry, moved or copied: what the put-back finds there or already back. */
};

const QString c_moving = QStringLiteral( "moving" );
const QString c_installing = QStringLiteral( "installing" );
const QString c_undone = QStringLiteral( "undone" );

/** Saves the marker whole, synced, or nothing. */
bool writeMarker( const QString& path, const Marker& marker )
{
  QStringList lines{ c_markerHeader, QStringLiteral( "state=" ) + marker.state, QStringLiteral( "when=" ) + marker.when.toString( Qt::ISODate ) };
  if( !marker.entry.isEmpty() )
    lines.append( QStringLiteral( "entry=" ) + marker.entry );
  for( const QString& name : marker.installed )
    lines.append( QStringLiteral( "installed=" ) + name );
  for( const QString& name : marker.aside )
    lines.append( QStringLiteral( "aside=" ) + name );
  QSaveFile file( path );
  if( file.open( QIODevice::WriteOnly ) && file.write( ( lines.join( QLatin1Char( '\n' ) ) + QLatin1Char( '\n' ) ).toUtf8() ) >= 0 && file.commit() )
    return true;
  qCWarning( lcDatabase ) << "BackupRestore cannot write" << LogText::ownPath( path ) << ":" << file.errorString();
  return false;
}

/** The marker at path; std::nullopt when it cannot be read as one. A name that is not a plain file name is refused. */
std::optional<Marker> readMarker( const QString& path )
{
  QFile file( path );
  if( !file.open( QIODevice::ReadOnly ) || file.size() > 64 * 1024 )
    return std::nullopt;
  const QStringList lines = QString::fromUtf8( file.readAll() ).split( QLatin1Char( '\n' ), Qt::SkipEmptyParts );
  if( lines.isEmpty() || lines.first() != c_markerHeader )
    return std::nullopt;
  const auto plain_name = []( const QString& name ) { return !name.isEmpty() && name != QLatin1String( ".." ) && !name.contains( QLatin1Char( '/' ) ) && !name.contains( QLatin1Char( '\\' ) ); };
  Marker marker;
  for( const QString& line : lines.mid( 1 ) )
  {
    const qsizetype equals = line.indexOf( QLatin1Char( '=' ) );
    const QString key = line.left( equals );
    const QString value = line.mid( equals + 1 );
    if( key == QLatin1String( "state" ) )
      marker.state = value;
    else if( key == QLatin1String( "when" ) )
      marker.when = QDateTime::fromString( value, Qt::ISODate );
    else if( key == QLatin1String( "entry" ) && plain_name( value ) )
      marker.entry = value;
    else if( key == QLatin1String( "installed" ) && plain_name( value ) )
      marker.installed.append( value );
    else if( key == QLatin1String( "aside" ) && plain_name( value ) )
      marker.aside.append( value );
    else
      return std::nullopt;
  }
  if( marker.state != c_moving && marker.state != c_installing && marker.state != c_undone )
    return std::nullopt;
  return marker;
}

/** The restore entry (b) made at when: the last of that second ("-2", "-3"... before the word); empty when none. */
QString restoreEntryAt( const QString& data_folder, const QDateTime& when )
{
  QString found;
  int found_index = 0;
  static const QRegularExpression c_index( QStringLiteral( "^\\d{8}-\\d{6}-(\\d+)-" ) );
  for( const SetAsideEntry& entry : SetAside::entries( data_folder ) )
  {
    if( entry.reason != SetAsideReason::Restore || entry.when != when )
      continue;
    const QRegularExpressionMatch match = c_index.match( entry.name );
    const int index = match.hasMatch() ? match.captured( 1 ).toInt() : 1;
    if( index > found_index )
    {
      found = entry.name;
      found_index = index;
    }
  }
  return found;
}

/** Removes what sits at path, a file, through remove; true when nothing is there. */
bool removeFile( const QString& path, const BackupRestore::RemoveFunction& remove )
{
  const QFileInfo info( path );
  if( !info.exists() && !info.isSymLink() )
    return true;
  if( remove( path ) )
    return true;
  qCWarning( lcDatabase ) << "BackupRestore cannot remove" << LogText::ownPath( path );
  return false;
}

/** The sync to use: the test's, or DiskSync. */
BackupRestore::SyncFunction syncOf( const BackupRestore::SyncFunction& sync )
{
  return sync ? sync : []( const QString& path, bool is_folder ) { return is_folder ? DiskSync::folder( path ) : DiskSync::file( path ); };
}

/**
 * Syncs path. **Deliberately never fatal**: what was written is whole either way, only its surviving a power cut is in
 * question, and a volume that cannot sync a folder (some network shares) must not make every restore impossible.
 */
void makeDurable( const BackupRestore::SyncFunction& sync, const QString& path, bool is_folder )
{
  if( !sync( path, is_folder ) )
    qCWarning( lcDatabase ) << "BackupRestore cannot sync" << LogText::ownPath( path ) << "to the disk: a power cut now may undo part of it";
}

} // anonymous namespace

BackupRestore::BackupRestore( const QString& data_folder, const QString& file_path ) :
    m_dataFolder( data_folder ),
    m_file( file_path ),
    m_freeSpace( &DiskSpace::availableBytes ),
    m_sync( syncOf( {} ) )
{
}

BackupRestore::~BackupRestore()
{
  SecretBytes::wipe( m_secretsBytes );
  if( m_copiesMade && !BackupCopies::sweep( m_dataFolder ) )
    qCWarning( lcDatabase ) << "BackupRestore left copies behind: the next start removes them";
}

void BackupRestore::setFreeSpace( FreeSpace free_space )
{
  m_freeSpace = std::move( free_space );
}

BackupRestoreResult BackupRestore::readHeader()
{
  if( m_headerRead )
    return BackupRestoreResult::Done;
  if( !m_file.open( QIODevice::ReadOnly ) )
  {
    qCWarning( lcDatabase ) << "BackupRestore cannot open" << LogText::ownPath( m_file.fileName() ) << ":" << m_file.errorString();
    return BackupRestoreResult::Damaged;
  }
  mp_reader = std::make_unique<BackupFileReader>( &m_file );
  const BackupFileFailure failure = mp_reader->readHeader();
  if( failure != BackupFileFailure::None )
  {
    qCWarning( lcDatabase ) << "BackupRestore refuses" << LogText::ownPath( m_file.fileName() ) << "at its header:" << int( failure );
    mp_reader.reset();
    m_file.close();
    return resultOf( failure );
  }
  m_headerRead = true;
  return BackupRestoreResult::Done;
}

bool BackupRestore::isSealed() const noexcept
{
  return mp_reader != nullptr && mp_reader->isSealed();
}

BackupRestoreResult BackupRestore::unpack( QString&& password )
{
  QString held = std::move( password );
  const auto wipe_held = [ &held ]()
  {
    SecretBytes::wipe( held );
    held.clear();
  };
  if( m_final )
  {
    wipe_held();
    return m_finalResult;
  }
  if( !m_headerRead )
  {
    wipe_held();
    return refuse( BackupRestoreResult::FailedNothingMoved );
  }

  // The file's size bounds every entry's content: the copies need no more, and the data folder keeps its own floor.
  const qint64 needed = m_file.size() + DiskSpace::c_minimumFreeBytes;
  const qint64 free = m_freeSpace( m_dataFolder );
  if( free >= 0 && free < needed )
  {
    qCWarning( lcDatabase ) << "BackupRestore refused: the data folder's volume has" << free << "bytes free," << needed << "needed";
    wipe_held();
    m_neededBytes = needed;
    return refuse( BackupRestoreResult::NotEnoughSpace );
  }

  const BackupFileFailure opened = mp_reader->open( held );
  wipe_held();
  if( opened == BackupFileFailure::WrongPassword )
  {
    qCDebug( lcDatabase ) << "BackupRestore: the password is not the file's; another may be tried";
    return BackupRestoreResult::WrongPassword;
  }
  if( opened != BackupFileFailure::None )
    return refuse( resultOf( opened ) );

  if( !BackupCopies::make( m_dataFolder ) )
    return refuse( BackupRestoreResult::FailedNothingMoved );
  m_copiesMade = true;

  BackupRestoreResult result = readEntries();
  if( result == BackupRestoreResult::Done )
    result = decodeKeys();
  if( result == BackupRestoreResult::Done )
    result = checkCopies();
  if( result != BackupRestoreResult::Done )
    return refuse( result );

  m_final = true;
  m_finalResult = BackupRestoreResult::Done;
  qCInfo( lcDatabase ) << "BackupRestore read the whole file:" << m_copiedKinds.size() << "file(s) copied, the settings" << ( m_hasSettings ? "and" : "absent," ) << "the secrets held";
  return BackupRestoreResult::Done;
}

BackupRestoreResult BackupRestore::readEntries()
{
  QSet<quint8> seen{ quint8( BackupEntryKind::Info ) }; // open() read it, first
  for( ;; )
  {
    quint8 kind = 0;
    quint64 length = 0;
    const BackupFileFailure failure = mp_reader->nextEntry( &kind, &length );
    if( failure != BackupFileFailure::None )
    {
      qCWarning( lcDatabase ) << "BackupRestore: the file is damaged at an entry:" << int( failure );
      return resultOf( failure );
    }
    if( kind == quint8( BackupEntryKind::End ) )
      break;
    if( kind >= quint8( BackupEntryKind::NumBackupEntryKinds ) )
    {
      qCDebug( lcDatabase ) << "BackupRestore skips an entry of kind" << kind << ", which this build does not know";
      continue; // nextEntry() reads what is left of it, its tags checked
    }
    // **Deliberately never "the last one wins"**: our export writes each kind once, so a second is a file made by something else.
    if( seen.contains( kind ) )
    {
      qCWarning( lcDatabase ) << "BackupRestore: the file holds a second entry of kind" << kind;
      return BackupRestoreResult::Damaged;
    }
    seen.insert( kind );

    BackupRestoreResult result = BackupRestoreResult::Done;
    switch( BackupEntryKind( kind ) )
    {
    case BackupEntryKind::MainDatabase:
    case BackupEntryKind::CacheDatabase:
    case BackupEntryKind::LegacyDatabase:
    case BackupEntryKind::Avatar:
      result = streamInto( BackupEntryKind( kind ) );
      break;
    case BackupEntryKind::Settings:
      result = readWhole( length, &m_settingsBytes );
      m_hasSettings = true;
      break;
    case BackupEntryKind::Secrets:
      result = readWhole( length, &m_secretsBytes );
      break;
    case BackupEntryKind::End:
    case BackupEntryKind::Info:
    case BackupEntryKind::NumBackupEntryKinds:
      break;
    }
    if( result != BackupRestoreResult::Done )
      return result;
  }

  if( !seen.contains( quint8( BackupEntryKind::MainDatabase ) ) || !seen.contains( quint8( BackupEntryKind::Secrets ) ) )
  {
    qCWarning( lcDatabase ) << "BackupRestore: the file holds no" << ( seen.contains( quint8( BackupEntryKind::MainDatabase ) ) ? "secrets" : "main database" );
    return BackupRestoreResult::Damaged;
  }
  return BackupRestoreResult::Done;
}

BackupRestoreResult BackupRestore::streamInto( BackupEntryKind kind )
{
  const QString path = BackupCopies::copyPath( m_dataFolder, BackupFileFormat::entryName( kind ) );
  QFile copy( path );
  if( !copy.open( QIODevice::WriteOnly | QIODevice::NewOnly ) )
  {
    qCWarning( lcDatabase ) << "BackupRestore cannot write" << LogText::ownPath( path ) << ":" << copy.errorString();
    return BackupRestoreResult::FailedNothingMoved;
  }
  m_copiedKinds.append( kind );
  while( !mp_reader->atEntryEnd() )
  {
    QByteArray chunk;
    const BackupFileFailure failure = mp_reader->readChunk( &chunk );
    if( failure != BackupFileFailure::None )
    {
      qCWarning( lcDatabase ) << "BackupRestore: the file is damaged in" << BackupFileFormat::entryName( kind ) << ":" << int( failure );
      return resultOf( failure );
    }
    if( copy.write( chunk ) != chunk.size() )
    {
      qCWarning( lcDatabase ) << "BackupRestore cannot write" << LogText::ownPath( path ) << ":" << copy.errorString();
      return BackupRestoreResult::FailedNothingMoved;
    }
  }
  if( !copy.flush() )
    return BackupRestoreResult::FailedNothingMoved;
  copy.close();
  makeDurable( m_sync, path, false ); // on the disk before (b) moves anything the copy replaces
  return BackupRestoreResult::Done;
}

BackupRestoreResult BackupRestore::readWhole( quint64 length, QByteArray* content )
{
  if( length > c_maxKeysEntryBytes )
  {
    qCWarning( lcDatabase ) << "BackupRestore: a keys entry of" << length << "bytes, more than any of ours";
    return BackupRestoreResult::Damaged;
  }
  // One buffer of the exact size, never grown: a grown buffer frees its earlier block, secrets in it, with no cleanse.
  QByteArray buffer( qsizetype( length ), Qt::Uninitialized );
  qsizetype at = 0;
  BackupRestoreResult result = BackupRestoreResult::Done;
  while( result == BackupRestoreResult::Done && !mp_reader->atEntryEnd() )
  {
    QByteArray chunk;
    const BackupFileFailure failure = mp_reader->readChunk( &chunk );
    if( failure != BackupFileFailure::None )
      result = resultOf( failure );
    else if( chunk.size() > buffer.size() - at )
      result = BackupRestoreResult::Damaged;
    else if( !chunk.isEmpty() )
    {
      std::memcpy( buffer.data() + at, chunk.constData(), size_t( chunk.size() ) );
      at += chunk.size();
    }
    SecretBytes::wipe( chunk );
  }
  if( result == BackupRestoreResult::Done && at != buffer.size() )
    result = BackupRestoreResult::Damaged;
  if( result != BackupRestoreResult::Done )
  {
    SecretBytes::wipe( buffer );
    return result;
  }
  *content = std::move( buffer );
  return BackupRestoreResult::Done;
}

BackupRestoreResult BackupRestore::decodeKeys()
{
  bool ok = false;
  {
    BackupSecretsPayload secrets = BackupSecretsPayload::fromByteArray( m_secretsBytes, &ok );
    SecretBytes::wipe( m_secretsBytes );
    m_secretsBytes.clear();
    if( !ok )
    {
      qCWarning( lcDatabase ) << "BackupRestore: the secrets entry does not decode";
      return BackupRestoreResult::Damaged;
    }
    m_secrets = std::move( secrets );
  }

  if( !m_hasSettings )
    return BackupRestoreResult::Done;
  const BackupSettingsPayload settings = BackupSettingsPayload::fromByteArray( m_settingsBytes, &ok );
  m_settingsBytes.clear();
  if( !ok )
  {
    qCWarning( lcDatabase ) << "BackupRestore: the settings entry does not decode";
    return BackupRestoreResult::Damaged;
  }
  // **Refused whole, never dropped**: our export never carries a Never key (the master secret, a secret's place), so one
  // here means a file made by something else -- and written over this folder's, it would replace what seals its secrets.
  for( auto it = settings.values().cbegin(); it != settings.values().cend(); ++it )
  {
    if( SettingsPortability::kindOf( it.key() ) == SettingsPortability::Kind::Never )
    {
      qCWarning( lcDatabase ) << "BackupRestore: the settings carry" << it.key() << ", which no backup of ours carries -- the file is refused";
      return BackupRestoreResult::Damaged;
    }
  }
  if( settings.droppedCount() > 0 )
    qCDebug( lcDatabase ) << "BackupRestore skips" << settings.droppedCount() << "setting(s) of a type this build does not know";
  m_settings = settings.values();
  return BackupRestoreResult::Done;
}

BackupRestoreResult BackupRestore::checkCopies()
{
  for( const BackupEntryKind kind : std::as_const( m_copiedKinds ) )
  {
    if( !isDatabase( kind ) )
      continue;
    const BackupRestoreResult result = checkDatabase( kind );
    if( result != BackupRestoreResult::Done )
      return result;
  }
  return BackupRestoreResult::Done;
}

BackupRestoreResult BackupRestore::checkDatabase( BackupEntryKind kind )
{
  const QString name = BackupFileFormat::entryName( kind );
  DatabaseConnection connection( QStringLiteral( "MMRestoreCheck" ) );
  // Read-only, the schema not trusted (openForReading()), before anything else reads the file.
  if( !connection.openForReading( BackupCopies::copyPath( m_dataFolder, name ) ) )
    return BackupRestoreResult::Damaged;

  bool whole = false;
  {
    QSqlQuery query( connection.database() );
    // SQLite's own advice for a database file from outside: cell sizes checked as pages are read, no memory map.
    if( query.exec( QStringLiteral( "PRAGMA cell_size_check=ON;" ) ) && query.exec( QStringLiteral( "PRAGMA mmap_size=0;" ) )
        && query.exec( QStringLiteral( "PRAGMA quick_check;" ) ) )
    {
      QStringList answers;
      while( query.next() )
        answers.append( query.value( 0 ).toString() );
      whole = answers == QStringList{ QStringLiteral( "ok" ) };
      if( !whole )
        qCWarning( lcDatabase ) << "BackupRestore: the copy of" << name << "fails SQLite's check:" << answers.mid( 0, 3 );
    }
    else
    {
      qCWarning( lcDatabase ) << "BackupRestore: the copy of" << name << "cannot be read as a database";
    }
  }
  if( !whole )
    return BackupRestoreResult::Damaged;

  // **Deliberately no trigger and no view at all**: our schema holds none, and an unsealed file is a digest anyone may
  // compute again -- a trigger edited in would run at every write of the restored database, trusted_schema or not.
  {
    QSqlQuery query( connection.database() );
    if( !query.exec( QStringLiteral( "SELECT type, name FROM sqlite_master WHERE type IN ('trigger', 'view');" ) ) )
    {
      qCWarning( lcDatabase ) << "BackupRestore: the copy of" << name << "has a schema that cannot be read";
      return BackupRestoreResult::Damaged;
    }
    if( query.next() )
    {
      qCWarning( lcDatabase ) << "BackupRestore: the copy of" << name << "holds a" << query.value( 0 ).toString() << query.value( 1 ).toString()
                              << ", which no database of ours has -- the file is refused";
      return BackupRestoreResult::Damaged;
    }
  }
  if( kind != BackupEntryKind::MainDatabase )
    return BackupRestoreResult::Done;

  switch( DatabaseMain::readMinimumReader( connection ) )
  {
  case DatabaseMain::MinimumReader::Readable:
    return BackupRestoreResult::Done;
  case DatabaseMain::MinimumReader::Newer:
    return BackupRestoreResult::NewerBuild;
  case DatabaseMain::MinimumReader::NotANumber:
  case DatabaseMain::MinimumReader::NoMetaTable:
  case DatabaseMain::MinimumReader::NotFound:
  case DatabaseMain::MinimumReader::Error:
    break;
  }
  // Our export copies a file DatabaseMain opened, which always holds its minimum reader.
  qCWarning( lcDatabase ) << "BackupRestore: the copy of" << name << "holds no minimum reader this build can read";
  return BackupRestoreResult::Damaged;
}

void BackupRestore::setRename( SetAside::RenameFunction rename )
{
  m_rename = std::move( rename );
}

void BackupRestore::setRemove( RemoveFunction remove )
{
  m_remove = std::move( remove );
}

void BackupRestore::setSync( SyncFunction sync )
{
  m_sync = syncOf( sync );
}

QString BackupRestore::markerPath( const QString& data_folder )
{
  return QDir( data_folder ).filePath( c_markerName );
}

BackupRestoreResult BackupRestore::install( QSettings& live_settings, EncryptedFileSecretStore& store, const QDateTime& when )
{
  if( !m_final || m_finalResult != BackupRestoreResult::Done )
    return BackupRestoreResult::FailedNothingMoved;
  const QFileInfo ini( live_settings.fileName() );
  if( QDir::cleanPath( ini.absolutePath() ) != QDir::cleanPath( QFileInfo( m_dataFolder ).absoluteFilePath() ) )
  {
    qCWarning( lcDatabase ) << "BackupRestore: the settings file is not in the data folder -- nothing restored";
    return BackupRestoreResult::FailedNothingMoved;
  }
  const SetAside::RenameFunction rename = m_rename ? m_rename : []( const QString& from, const QString& to ) { return QFile::rename( from, to ); };
  const auto live_name = [ &live_settings ]( BackupEntryKind kind )
  {
    return kind == BackupEntryKind::Avatar ? QFileInfo( LocalUserStore::avatarFilePath( live_settings ) ).fileName() : BackupFileFormat::entryName( kind );
  };
  Marker marker{ c_moving, when, QString(), {}, {} };
  for( const BackupEntryKind kind : std::as_const( m_copiedKinds ) )
    marker.installed.append( live_name( kind ) );
  const QString marker_path = markerPath( m_dataFolder );
  const QStringList moved = SetAside::databaseFiles() + QStringList{ live_name( BackupEntryKind::Avatar ) };
  const QStringList copied{ ini.fileName(), c_secretsName };
  // What (b) puts in the entry, named before it moves a file: the put-back tells "still in the entry" from "back already".
  for( const QString& name : moved + copied )
    if( QFileInfo::exists( QDir( m_dataFolder ).filePath( name ) ) )
      marker.aside.append( name );
  const bool anything = !marker.aside.isEmpty();

  // The copies' names on the disk before anything they replace moves.
  makeDurable( m_sync, BackupCopies::folderPath( m_dataFolder ), true );
  // (b) The copy of the ini holds what this run has: written out first.
  live_settings.sync();
  if( !writeMarker( marker_path, marker ) )
  {
    QFile::remove( marker_path );
    return BackupRestoreResult::FailedNothingMoved; // writeMarker() said why
  }
  makeDurable( m_sync, m_dataFolder, true ); // the marker's name, before the first rename it answers for
  const std::optional<QString> entry = SetAside::moveKeepingCopies( m_dataFolder, SetAsideReason::Restore, moved, copied, when, rename );
  if( anything && !entry.has_value() )
    return undo( live_settings );
  if( entry.has_value() )
  {
    makeDurable( m_sync, QDir( m_dataFolder ).filePath( QLatin1String( SetAside::c_folderName ) + QLatin1Char( '/' ) + *entry ), true );
    makeDurable( m_sync, QDir( m_dataFolder ).filePath( QLatin1String( SetAside::c_folderName ) ), true );
  }
  makeDurable( m_sync, m_dataFolder, true ); // (b)'s renames, before the marker says (c) began
  marker.state = c_installing;
  marker.entry = entry.value_or( QString() );
  if( !writeMarker( marker_path, marker ) )
    return undo( live_settings );
  makeDurable( m_sync, m_dataFolder, true );

  // (c) The copies into place, the settings, the secrets in one save.
  for( const BackupEntryKind kind : std::as_const( m_copiedKinds ) )
  {
    if( !rename( BackupCopies::copyPath( m_dataFolder, BackupFileFormat::entryName( kind ) ), QDir( m_dataFolder ).filePath( live_name( kind ) ) ) )
    {
      qCWarning( lcDatabase ) << "BackupRestore cannot put" << live_name( kind ) << "in place";
      return undo( live_settings );
    }
  }
  makeDurable( m_sync, m_dataFolder, true );
  makeDurable( m_sync, BackupCopies::folderPath( m_dataFolder ), true );
  if( m_hasSettings )
  {
    const QStringList dropped = SettingsPortability::apply( m_settings, live_settings );
    if( !dropped.isEmpty() )
      qCDebug( lcDatabase ) << "BackupRestore leaves out" << dropped.size() << "setting(s) no backup carries:" << dropped;
  }
  KeepMessagesHold::beginAfterRestore( live_settings ); // also with no settings in the backup: this computer's rules would delete all the same
  live_settings.sync();
  if( live_settings.status() != QSettings::NoError )
  {
    qCWarning( lcDatabase ) << "BackupRestore cannot write the settings";
    return undo( live_settings );
  }
  if( store.writeAll( m_secrets.secrets() ) != SecretStoreInterface::Result::Ok )
  {
    qCWarning( lcDatabase ) << "BackupRestore cannot write the secrets";
    return undo( live_settings );
  }
  // The ini and the secrets are saved through renames of their own: every name of (c) on the disk before the marker goes.
  makeDurable( m_sync, m_dataFolder, true );
  if( !QFile::remove( marker_path ) )
    qCCritical( lcDatabase ) << "BackupRestore restored the backup but cannot remove" << LogText::ownPath( marker_path ) << "-- the next start would put the old data back";
  makeDurable( m_sync, m_dataFolder, true ); // a marker back after a power cut would put the old data back
  m_copiedKinds.clear();
  if( !BackupCopies::sweep( m_dataFolder ) ) // emptied by the renames: the folder goes
    qCWarning( lcDatabase ) << "BackupRestore left its copies' folder behind: the next start removes it";
  m_copiesMade = false;
  qCInfo( lcDatabase ) << "BackupRestore restored the backup; what was there is set aside in" << marker.entry;
  return BackupRestoreResult::Done;
}

BackupRestoreResult BackupRestore::undo( QSettings& live_settings )
{
  qCWarning( lcDatabase ) << "BackupRestore failed part way: putting everything back";
  const Recovery recovery = putBack( m_dataFolder, m_rename, m_remove, m_sync );
  live_settings.sync(); // the ini put back is read again; nothing is pending, the apply was synced
  if( recovery == Recovery::Failed )
    return BackupRestoreResult::Failed; // the marker stays as it was: the next start goes on
  // Said by the next start, as a crash's put-back is.
  if( !writeMarker( markerPath( m_dataFolder ), Marker{ c_undone, QDateTime(), QString(), {}, {} } ) )
    qCWarning( lcDatabase ) << "BackupRestore put everything back but cannot leave word for the next start";
  makeDurable( m_sync, m_dataFolder, true );
  return BackupRestoreResult::Failed;
}

BackupRestore::Recovery BackupRestore::putBack( const QString& data_folder, const SetAside::RenameFunction& rename, const RemoveFunction& remove,
                                                const SyncFunction& sync )
{
  const QString marker_path = markerPath( data_folder );
  if( !QFileInfo::exists( marker_path ) )
    return Recovery::NothingToDo;
  const std::optional<Marker> marker = readMarker( marker_path );
  if( !marker.has_value() )
  {
    qCCritical( lcDatabase ) << "BackupRestore cannot read" << LogText::ownPath( marker_path ) << "-- the data folder is left as it is";
    return Recovery::Failed;
  }
  const SetAside::RenameFunction rename_file = rename ? rename : []( const QString& from, const QString& to ) { return QFile::rename( from, to ); };
  const RemoveFunction remove_file = remove ? remove : []( const QString& path ) { return QFile::remove( path ); };
  const SyncFunction sync_path = syncOf( sync );
  const QDir data( data_folder );

  if( marker->state != c_undone )
  {
    qCWarning( lcDatabase ) << "BackupRestore: a restore did not finish (" << marker->state << ") -- putting the data folder back as it was";
    // **Deliberately decided by the marker and the entry alone, never by a step counted**: a put-back stopped anywhere
    // (a crash, a rename refused) is run again from the start and does only what is left. A name (b) set aside is
    // either still in the entry -- it goes back over whatever holds its place -- or back already, and then nothing of
    // it is touched: removing it again would delete the old file just put back.
    if( marker->state == c_installing )
    {
      // What (c) put in place with nothing old of that name set aside goes, with any journal beside it.
      for( const QString& name : marker->installed )
        for( const QString& suffix : c_journalSuffixes )
          if( !marker->aside.contains( name + suffix ) && !removeFile( data.filePath( name + suffix ), remove_file ) )
            return Recovery::Failed;
    }
    const QString entry = marker->entry.isEmpty() ? restoreEntryAt( data_folder, marker->when ) : marker->entry;
    const QString entry_path = entry.isEmpty() ? QString() : data.filePath( QLatin1String( SetAside::c_folderName ) + QLatin1Char( '/' ) + entry );
    if( !entry_path.isEmpty() && QFileInfo( entry_path ).isDir() )
    {
      const QDir entry_dir( entry_path );
      for( const QString& name : entry_dir.entryList( QDir::Files | QDir::Hidden | QDir::System ) )
      {
        // Still in the entry: it goes over its live name -- what (c) put there, or the copy's own original.
        if( !removeFile( data.filePath( name ), remove_file ) || !rename_file( entry_dir.filePath( name ), data.filePath( name ) ) )
        {
          qCCritical( lcDatabase ) << "BackupRestore cannot put" << name << "back from" << LogText::ownPath( entry_path );
          return Recovery::Failed;
        }
      }
      data.rmdir( QLatin1String( SetAside::c_folderName ) + QLatin1Char( '/' ) + entry );
      data.rmdir( QLatin1String( SetAside::c_folderName ) );
    }
  }
  makeDurable( sync_path, data_folder, true ); // everything back on the disk before the marker that answers for it goes
  if( !QFile::remove( marker_path ) )
  {
    qCCritical( lcDatabase ) << "BackupRestore cannot remove" << LogText::ownPath( marker_path );
    return Recovery::Failed;
  }
  makeDurable( sync_path, data_folder, true );
  qCWarning( lcDatabase ) << "BackupRestore: the data folder is as it was before the restore";
  return Recovery::PutBack;
}

BackupRestoreResult BackupRestore::refuse( BackupRestoreResult result )
{
  m_final = true;
  m_finalResult = result;
  SecretBytes::wipe( m_settingsBytes );
  m_settingsBytes.clear();
  SecretBytes::wipe( m_secretsBytes );
  m_secretsBytes.clear();
  m_secrets = BackupSecretsPayload();
  m_settings.clear();
  m_hasSettings = false;
  m_copiedKinds.clear();
  if( m_copiesMade )
  {
    if( !BackupCopies::sweep( m_dataFolder ) )
      qCWarning( lcDatabase ) << "BackupRestore left copies behind: the next start removes them";
    m_copiesMade = false;
  }
  mp_reader.reset();
  m_file.close();
  qCWarning( lcDatabase ) << "BackupRestore refused the file:" << int( result );
  return result;
}
