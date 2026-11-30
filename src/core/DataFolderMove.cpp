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

#include "DataFolderMove.h"
#include "Log.h"
#include "LogText.h"
#include "PrivateFolder.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace
{

constexpr auto c_copySuffix = ".partial";
constexpr qint64 c_compareChunkBytes = 64 * 1024;

QDir::Filters treeFilters()
{
  return QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot;
}

} // anonymous namespace

DataFolderMove::DataFolderMove( const QString& previous_folder, const QString& folder, InUseProbe in_use, RenameFunction rename,
                                CopyFileFunction copy_file )
 : m_previousFolder( QDir::cleanPath( previous_folder ) ),
   m_folder( QDir::cleanPath( folder ) ),
   m_inUse( std::move( in_use ) ),
   m_rename( rename ? std::move( rename ) : RenameFunction( []( const QString& from, const QString& to ) { return QDir().rename( from, to ); } ) ),
   m_copyFile( copy_file ? std::move( copy_file ) : CopyFileFunction( []( const QString& from, const QString& to ) { return QFile::copy( from, to ); } ) )
{
}

void DataFolderMove::run()
{
  const QDir folder( m_folder );
  // An empty new folder is no data: removed (rmdir refuses a folder that is not empty) so the previous one can move in.
  if( folder.exists() && folder.isEmpty( treeFilters() ) && QDir( m_previousFolder ).exists() )
    QDir().rmdir( m_folder );

  const bool has_folder = QDir( m_folder ).exists();
  const bool has_previous = QDir( m_previousFolder ).exists();

  if( has_folder )
  {
    m_outcome = has_previous ? Outcome::BothPresent : Outcome::AlreadyMoved;
    m_usedFolder = m_folder;
    return;
  }

  if( !has_previous )
  {
    if( QDir().mkpath( m_folder ) )
    {
      m_outcome = Outcome::Created;
      m_usedFolder = m_folder;
    }
    else
    {
      m_outcome = Outcome::NotCreatable;
    }
    return;
  }

  if( m_inUse && m_inUse( m_previousFolder ) )
  {
    m_outcome = Outcome::InUse;
    m_usedFolder = m_previousFolder;
    return;
  }

  move();
}

void DataFolderMove::move()
{
  const QString parent_path = QFileInfo( m_folder ).absolutePath();
  if( !QDir().mkpath( parent_path ) )
  {
    m_outcome = Outcome::CopyFailed;
    m_usedFolder = m_previousFolder;
    m_detail = QStringLiteral( "cannot create %1" ).arg( LogText::ownPath( parent_path ) );
    return;
  }

  if( m_rename( m_previousFolder, m_folder ) )
  {
    m_outcome = Outcome::Renamed;
    m_usedFolder = m_folder;
    makeOwnerOnly();
    removeEmptyParent();
    return;
  }

  const QString copy_path = m_folder + QLatin1String( c_copySuffix );
  if( QDir( copy_path ).exists() )
    QDir( copy_path ).removeRecursively(); // what a run stopped half way left: never trusted

  if( !copyTree( m_previousFolder, copy_path ) || !sameTree( m_previousFolder, copy_path ) || !m_rename( copy_path, m_folder ) )
  {
    if( m_detail.isEmpty() )
      m_detail = QStringLiteral( "cannot put the copy %1 in place" ).arg( LogText::ownPath( copy_path ) );
    QDir( copy_path ).removeRecursively();
    m_outcome = Outcome::CopyFailed;
    m_usedFolder = m_previousFolder;
    return;
  }

  m_outcome = Outcome::Copied;
  m_usedFolder = m_folder;
  makeOwnerOnly();
  if( !QDir( m_previousFolder ).removeRecursively() )
    m_detail = QStringLiteral( "the previous folder could not be removed, it stays beside the new one" );
  else
    removeEmptyParent();
}

void DataFolderMove::makeOwnerOnly()
{
  // An earlier build's folder took the system's default modes, and a folder kept them through a rename.
  if( !PrivateFolder::makeTree( m_folder ) )
    qCWarning( lcApp ) << "DataFolderMove: the moved folder" << qPrintable( LogText::ownPath( m_folder ) ) << "cannot be made private";
}

bool DataFolderMove::copyTree( const QString& from, const QString& to )
{
  if( !QDir().mkpath( to ) )
  {
    m_detail = QStringLiteral( "cannot create %1" ).arg( LogText::ownPath( to ) );
    return false;
  }
  // Closed to others while it fills: the copy is the person's data before it is in place.
  QFile::setPermissions( to, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner );
  const QFileInfoList entries = QDir( from ).entryInfoList( treeFilters() );
  for( const QFileInfo& entry : entries )
  {
    const QString target = to + QLatin1Char( '/' ) + entry.fileName();
    if( entry.isSymLink() )
    {
      m_detail = QStringLiteral( "%1 is a symbolic link" ).arg( LogText::ownPath( entry.filePath() ) );
      return false;
    }
    if( entry.isDir() )
    {
      if( !copyTree( entry.filePath(), target ) )
        return false;
      continue;
    }
    if( !m_copyFile( entry.filePath(), target ) )
    {
      m_detail = QStringLiteral( "cannot copy %1" ).arg( LogText::ownPath( entry.filePath() ) );
      return false;
    }
  }
  // Last: a source folder closed to writing would otherwise close its copy before it is filled. Its owner's bits only.
  QFile::setPermissions( to, PrivateFolder::ownerOnly( QFileInfo( from ).permissions() ) );
  return true;
}

bool DataFolderMove::sameTree( const QString& from, const QString& to )
{
  const QFileInfoList entries = QDir( from ).entryInfoList( treeFilters() );
  if( entries.size() != QDir( to ).entryInfoList( treeFilters() ).size() )
  {
    m_detail = QStringLiteral( "%1 and its copy hold different entries" ).arg( LogText::ownPath( from ) );
    return false;
  }
  for( const QFileInfo& entry : entries )
  {
    const QString target = to + QLatin1Char( '/' ) + entry.fileName();
    if( entry.isDir() ? !sameTree( entry.filePath(), target ) : !sameFile( entry.filePath(), target ) )
    {
      if( m_detail.isEmpty() )
        m_detail = QStringLiteral( "the copy of %1 differs" ).arg( LogText::ownPath( entry.filePath() ) );
      return false;
    }
  }
  return true;
}

bool DataFolderMove::sameFile( const QString& first_path, const QString& second_path )
{
  QFile first( first_path );
  QFile second( second_path );
  if( !first.open( QIODevice::ReadOnly ) || !second.open( QIODevice::ReadOnly ) || first.size() != second.size() )
    return false;
  while( !first.atEnd() )
  {
    if( first.read( c_compareChunkBytes ) != second.read( c_compareChunkBytes ) )
      return false;
  }
  return second.atEnd();
}

void DataFolderMove::removeEmptyParent() const
{
  // The folder that held only the previous one (an organisation's folder): gone with it, never anything else.
  QDir().rmdir( QFileInfo( m_previousFolder ).absolutePath() );
}

bool DataFolderMove::isWarning() const noexcept
{
  return m_outcome == Outcome::BothPresent || m_outcome == Outcome::InUse || m_outcome == Outcome::CopyFailed
         || m_outcome == Outcome::NotCreatable || ( m_outcome == Outcome::Copied && !m_detail.isEmpty() );
}

QString DataFolderMove::report() const
{
  QString line;
  switch( m_outcome )
  {
  case Outcome::NotRun:
    line = QStringLiteral( "not run" );
    break;
  case Outcome::Created:
    line = QStringLiteral( "created the data folder %1" ).arg( LogText::ownPath( m_folder ) );
    break;
  case Outcome::AlreadyMoved:
    line = QStringLiteral( "using the data folder %1" ).arg( LogText::ownPath( m_folder ) );
    break;
  case Outcome::Renamed:
    line = QStringLiteral( "moved the data folder %1 to %2" ).arg( LogText::ownPath( m_previousFolder ), LogText::ownPath( m_folder ) );
    break;
  case Outcome::Copied:
    line = QStringLiteral( "copied the data folder %1 to %2 (the rename failed), compared byte by byte" ).arg( LogText::ownPath( m_previousFolder ), LogText::ownPath( m_folder ) );
    break;
  case Outcome::BothPresent:
    line = QStringLiteral( "both %1 and the earlier %2 exist -- using the first, the earlier left untouched" ).arg( LogText::ownPath( m_folder ), LogText::ownPath( m_previousFolder ) );
    break;
  case Outcome::InUse:
    line = QStringLiteral( "the earlier data folder %1 is in use by another process -- not moved, used as it is" ).arg( LogText::ownPath( m_previousFolder ) );
    break;
  case Outcome::CopyFailed:
    line = QStringLiteral( "could not move the data folder %1 to %2 -- using it where it is, retried at the next start" ).arg( LogText::ownPath( m_previousFolder ), LogText::ownPath( m_folder ) );
    break;
  case Outcome::NotCreatable:
    line = QStringLiteral( "cannot create the data folder %1" ).arg( LogText::ownPath( m_folder ) );
    break;
  }
  if( !m_detail.isEmpty() )
    line += QStringLiteral( " -- " ) + m_detail;
  return line;
}
