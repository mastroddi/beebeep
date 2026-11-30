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


#include "ConsoleFileRoot.h"

#include <QDir>
#include <QFileInfo>
#include <QStringList>

#include <utility>

namespace
{

#if defined( Q_OS_WIN )
constexpr Qt::CaseSensitivity c_pathCaseSensitivity = Qt::CaseInsensitive;
#else
constexpr Qt::CaseSensitivity c_pathCaseSensitivity = Qt::CaseSensitive;
#endif

/** @brief True when text begins with two separators, whichever way they lean: another computer, a device, or a `\\?\` path. */
bool startsWithTwoSeparators( const QString& text )
{
  return text.size() >= 2 && ( text.at( 0 ) == QLatin1Char( '/' ) || text.at( 0 ) == QLatin1Char( '\\' ) )
         && ( text.at( 1 ) == QLatin1Char( '/' ) || text.at( 1 ) == QLatin1Char( '\\' ) );
}

} // anonymous namespace

ConsoleFileRoot ConsoleFileRoot::fromFolder( const QString& folder, QString* error, ConsoleFileRootRefusal* refusal )
{
  const auto refuse = [ & ]( ConsoleFileRootRefusal why, const QString& text )
  {
    *error = text;
    if( refusal != nullptr )
      *refusal = why;
    return ConsoleFileRoot();
  };

  if( refusal != nullptr )
    *refusal = ConsoleFileRootRefusal::None;
  const QFileInfo folder_info( folder );
  if( folder.isEmpty() || folder_info.isRelative() )
    return refuse( ConsoleFileRootRefusal::NotAbsolute, QStringLiteral( "console file root \"%1\": must be an absolute path" ).arg( folder ) );
  if( !folder_info.exists() )
    return refuse( ConsoleFileRootRefusal::Missing, QStringLiteral( "console file root %1: does not exist" ).arg( folder ) );
  if( !folder_info.isDir() )
    return refuse( ConsoleFileRootRefusal::NotAFolder, QStringLiteral( "console file root %1: is not a folder" ).arg( folder ) );
  if( !folder_info.isReadable() )
    return refuse( ConsoleFileRootRefusal::NotReadable, QStringLiteral( "console file root %1: cannot be read" ).arg( folder ) );

  ConsoleFileRoot file_root;
  file_root.m_folder = realPath( folder_info.absoluteFilePath() );
  if( file_root.m_folder.isEmpty() ) // gone, or a component not traversable, since the checks above
    return refuse( ConsoleFileRootRefusal::NotReadable, QStringLiteral( "console file root %1: cannot be resolved" ).arg( folder ) );
  file_root.m_givenFolder = QDir::cleanPath( QDir::fromNativeSeparators( folder_info.absoluteFilePath() ) );
  return file_root;
}

QString ConsoleFileRoot::resolve( const QString& path, QString* refusal ) const
{
  if( refusal )
    refusal->clear();
  if( m_folder.isEmpty() || path.isEmpty() )
    return QString();

  // **Nothing is opened before the path is lexically inside**: on Windows
  // opening \\host\share\x already hands the host the user's sign-in. A
  // network or device spelling (two separators first, whichever way they
  // lean: \\host, //host, \\?\, \\.\) is refused as it is written, and
  // the cleaned absolute path must lie below the root before any open --
  // the open then still decides where it really leads. A root the operator
  // put on a share is theirs: a path relative to it is admitted.
  if( startsWithTwoSeparators( path ) )
    return QString();
  // An absolute path ignores the folder; a relative one is the root's, never the process's working directory.
  const QFileInfo path_info( QDir( m_folder ), path );
  const QString lexical_path = QDir::cleanPath( QDir::fromNativeSeparators( path_info.absoluteFilePath() ) );
  if( !( isAtOrBelow( lexical_path ) || isAtOrBelow( lexical_path, m_givenFolder ) ) )
    return QString();
  // A regular file only: a folder is nothing to send, and a FIFO or a device would block the thread that opens it.
  QStringList all_names;
  const QString canonical_path = realPathOfRegularFile( lexical_path, &all_names );
  if( canonical_path.isEmpty() || !isAtOrBelow( canonical_path ) )
    return QString();

  // Inside, so its existence is no secret: the reason may be told. The name outside is not.
  for( const QString& name : std::as_const( all_names ) )
  {
    if( !isAtOrBelow( name ) )
    {
      if( refusal )
        *refusal = QStringLiteral( "the file has another name outside the console's file root (a hard link)" );
      return QString();
    }
  }
  return canonical_path;
}

bool ConsoleFileRoot::contains( const QString& path ) const
{
  if( m_folder.isEmpty() || path.isEmpty() )
    return false;

  // A path not created yet (a data folder on its first start) is where its nearest existing ancestor
  // leads, the rest appended: canonicalFilePath() alone would answer "nowhere", and the check would pass.
  QFileInfo existing( QDir::cleanPath( QFileInfo( path ).absoluteFilePath() ) );
  QStringList missing_names;
  while( !existing.exists() )
  {
    const QString parent_path = existing.absolutePath();
    if( parent_path == existing.absoluteFilePath() )
      return false; // not even the top of the filesystem exists
    missing_names.prepend( existing.fileName() );
    existing = QFileInfo( parent_path );
  }

  QString canonical_path = realPath( existing.absoluteFilePath() );
  if( canonical_path.isEmpty() )
    return false;
  for( const QString& name : std::as_const( missing_names ) )
    canonical_path = QDir( canonical_path ).filePath( name );
  return isAtOrBelow( canonical_path );
}

bool ConsoleFileRoot::isAtOrBelow( const QString& canonical_path ) const
{
  return isAtOrBelow( canonical_path, m_folder );
}

bool ConsoleFileRoot::isAtOrBelow( const QString& path, const QString& folder )
{
  if( folder.isEmpty() )
    return false;
  if( path.compare( folder, c_pathCaseSensitivity ) == 0 )
    return true;

  // "/" (or "C:/") already ends in a separator; every other root gets one, so /data/bot never admits /data/bot2.
  const QString prefix = folder.endsWith( QLatin1Char( '/' ) ) ? folder : folder + QLatin1Char( '/' );
  return path.startsWith( prefix, c_pathCaseSensitivity );
}
