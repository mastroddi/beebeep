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

#include "BackupCopies.h"
#include "BackupEntryKind.h"
#include "BackupExclusion.h"
#include "BackupFileFormat.h"
#include "Log.h"
#include "LogText.h"
#include "PrivateFolder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace
{

const QString c_folderName = QStringLiteral( "backup-copies" );

/** The kinds an export or a restore copies into the folder. */
constexpr BackupEntryKind c_copiedKinds[] = { BackupEntryKind::MainDatabase, BackupEntryKind::CacheDatabase, BackupEntryKind::LegacyDatabase, BackupEntryKind::Avatar };

/** What SQLite may leave beside a copy it was writing. */
const QStringList c_journalSuffixes = { QString(), QStringLiteral( "-journal" ), QStringLiteral( "-wal" ), QStringLiteral( "-shm" ) };

/** Whether something sits at path, a dangling link included. */
bool somethingAt( const QFileInfo& info )
{
  return info.exists() || info.isSymLink() || info.isJunction();
}

/**
 * Removes what sits at path, never through it: a link or a junction as
 * itself, a folder with what it holds (a link inside it as a link), a file.
 */
bool removeWhatIsAt( const QString& path )
{
  const QFileInfo info( path );
  if( info.isSymLink() || info.isJunction() )
    return QFile::remove( path ) || QDir().rmdir( path ); // a link to a folder is a folder to Windows: removed as one, its target untouched
  if( info.isDir() )
    return QDir( path ).removeRecursively();
  return QFile::remove( path );
}

/** Whether folder is a real folder at its own place in data_folder: no link at it, none on the way from data_folder. */
bool isOwnFolder( const QString& data_folder, const QString& folder )
{
  const QFileInfo info( folder );
  if( info.isSymLink() || info.isJunction() || !info.isDir() )
    return false;
  const QString canonical_data = QFileInfo( data_folder ).canonicalFilePath();
  return !canonical_data.isEmpty() && info.canonicalFilePath() == QDir( canonical_data ).filePath( c_folderName );
}

} // anonymous namespace

namespace BackupCopies
{

QString folderPath( const QString& data_folder )
{
  return QDir( data_folder ).filePath( c_folderName );
}

QString copyPath( const QString& data_folder, const QString& entry_name )
{
  return QDir( folderPath( data_folder ) ).filePath( entry_name );
}

bool make( const QString& data_folder )
{
  if( !sweep( data_folder ) )
    return false;
  const QString folder = folderPath( data_folder );
  // Left by the sweep when something not its own is in it; made here otherwise, never through a link.
  if( !isOwnFolder( data_folder, folder ) && ( !QDir( data_folder ).mkdir( c_folderName ) || !isOwnFolder( data_folder, folder ) ) )
  {
    qCWarning( lcDatabase ) << "BackupCopies cannot make" << LogText::ownPath( folder );
    return false;
  }
  if( !PrivateFolder::make( folder ) )
    qCWarning( lcDatabase ) << "BackupCopies cannot make" << LogText::ownPath( folder ) << "private";
  BackupExclusion::excludeFromBackup( folder );
  return true;
}

bool sweep( const QString& data_folder )
{
  const QString folder = folderPath( data_folder );
  const QFileInfo folder_info( folder );
  if( !somethingAt( folder_info ) )
    return true;

  // Our name in our folder: a link there, or a file, is a leftover and goes as itself; nothing is touched through it.
  if( !isOwnFolder( data_folder, folder ) )
  {
    if( folder_info.isDir() && !folder_info.isSymLink() && !folder_info.isJunction() )
    {
      // A real folder whose path does not resolve to its own place: nothing in it is touched.
      qCWarning( lcDatabase ) << "BackupCopies leaves" << LogText::ownPath( folder ) << ": it does not resolve to its own place in the data folder";
      return false;
    }
    if( removeWhatIsAt( folder ) )
    {
      qCDebug( lcDatabase ) << "BackupCopies removed" << LogText::ownPath( folder ) << ": not a folder of its own";
      return true;
    }
    qCWarning( lcDatabase ) << "BackupCopies cannot remove" << LogText::ownPath( folder ) << ", which is not a folder of its own";
    return false;
  }

  bool all_removed = true;
  for( const BackupEntryKind kind : c_copiedKinds )
  {
    for( const QString& suffix : c_journalSuffixes )
    {
      const QString path = copyPath( data_folder, BackupFileFormat::entryName( kind ) + suffix );
      if( !somethingAt( QFileInfo( path ) ) )
        continue;
      if( removeWhatIsAt( path ) )
      {
        qCDebug( lcDatabase ) << "BackupCopies removed the leftover" << LogText::ownPath( path );
      }
      else
      {
        qCWarning( lcDatabase ) << "BackupCopies cannot remove the leftover" << LogText::ownPath( path );
        all_removed = false;
      }
    }
  }

  if( !QDir().rmdir( folder ) && all_removed )
    qCDebug( lcDatabase ) << "BackupCopies leaves" << LogText::ownPath( folder ) << ": something not its own is in it";
  return all_removed;
}

} // namespace BackupCopies
