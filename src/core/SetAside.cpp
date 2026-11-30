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


#include "SetAside.h"
#include "Log.h"
#include "LogText.h"

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>

#include <algorithm>

namespace
{

/** The stamp of an entry's name, local time to the second. */
constexpr auto c_stampFormat = "yyyyMMdd-HHmmss";

/** The words a reason is written with, in SetAsideReason's order. */
const QStringList c_reasonWords = { QStringLiteral( "new-keys" ), QStringLiteral( "start-fresh" ), QStringLiteral( "restore" ), QStringLiteral( "secrets-unreadable" ) };

/** An entry's name: the stamp, an optional "-N" for a second one in the same second, the reason's word. Nothing else is ours. */
const QRegularExpression c_entryName( QStringLiteral( "^(\\d{8}-\\d{6})(?:-(\\d{1,3}))?-([a-z]+(?:-[a-z]+)*)$" ) );

/** The entry's reason and time, when name is one SetAside makes. */
[[nodiscard]] std::optional<std::pair<SetAsideReason, QDateTime>> parseEntryName( const QString& name )
{
  const QRegularExpressionMatch match = c_entryName.match( name );
  if( !match.hasMatch() )
    return std::nullopt;
  const qsizetype word = c_reasonWords.indexOf( match.captured( 3 ) );
  const QDateTime when = QDateTime::fromString( match.captured( 1 ), QLatin1String( c_stampFormat ) );
  if( word < 0 || !when.isValid() )
    return std::nullopt;
  return std::make_pair( static_cast<SetAsideReason>( word ), when );
}

[[nodiscard]] QString rootOf( const QString& data_folder )
{
  return data_folder + QLatin1Char( '/' ) + QLatin1String( SetAside::c_folderName );
}

} // anonymous namespace

QStringList SetAside::databaseFiles()
{
  QStringList names;
  // The 5.x directory too: sealed by the same password, it would be half dropped at the next start (its user rows no
  // longer decrypt) instead of kept.
  for( const QString& database : { QStringLiteral( "beebeep.db" ), QStringLiteral( "beecache.db" ), QStringLiteral( "beelegacy.db" ) } )
    for( const QString& suffix : { QString(), QStringLiteral( "-wal" ), QStringLiteral( "-shm" ), QStringLiteral( "-journal" ) } )
      names.append( database + suffix );
  return names;
}

QString SetAside::reasonWord( SetAsideReason reason )
{
  const int index = static_cast<int>( reason );
  return index >= 0 && index < c_reasonWords.size() ? c_reasonWords.at( index ) : QString();
}

std::optional<QString> SetAside::move( const QString& data_folder, SetAsideReason reason, const QStringList& file_names, const QDateTime& when,
                                       const RenameFunction& rename )
{
  return moveKeepingCopies( data_folder, reason, file_names, {}, when, rename );
}

std::optional<QString> SetAside::moveKeepingCopies( const QString& data_folder, SetAsideReason reason, const QStringList& moved_names,
                                                    const QStringList& copied_names, const QDateTime& when, const RenameFunction& rename )
{
  const RenameFunction rename_file = rename ? rename : []( const QString& from, const QString& to ) { return QFile::rename( from, to ); };
  const auto present_of = [ &data_folder ]( const QStringList& names )
  {
    QStringList present;
    for( const QString& name : names )
      if( QFileInfo::exists( data_folder + QLatin1Char( '/' ) + name ) )
        present.append( name );
    return present;
  };
  const QStringList present = present_of( moved_names );
  const QStringList to_copy = present_of( copied_names );
  if( ( present.isEmpty() && to_copy.isEmpty() ) || reasonWord( reason ).isEmpty() )
    return std::nullopt;

  // The entry: a stamp already taken in this second gets "-2", "-3"... before the word.
  const QString root = rootOf( data_folder );
  const QString stamp = when.toString( QLatin1String( c_stampFormat ) );
  QString entry = stamp + QLatin1Char( '-' ) + reasonWord( reason );
  for( int index = 2; QFileInfo::exists( root + QLatin1Char( '/' ) + entry ); ++index )
    entry = QStringLiteral( "%1-%2-%3" ).arg( stamp ).arg( index ).arg( reasonWord( reason ) );
  const QString entry_path = root + QLatin1Char( '/' ) + entry;
  if( !QDir().mkpath( entry_path ) )
  {
    qCWarning( lcApp ) << "SetAside cannot make" << qPrintable( LogText::ownPath( entry_path ) ) << "-- nothing set aside";
    QDir().rmdir( root ); // only if this call made it and it is empty
    return std::nullopt;
  }

  // The copies first: undone by a removal, where a move is undone by a rename that may fail.
  const auto drop_copies = [ & ]( const QStringList& copied )
  {
    for( const QString& name : copied )
      QFile::remove( entry_path + QLatin1Char( '/' ) + name );
  };
  QStringList copied;
  for( const QString& name : std::as_const( to_copy ) )
  {
    if( QFile::copy( data_folder + QLatin1Char( '/' ) + name, entry_path + QLatin1Char( '/' ) + name ) )
    {
      copied.append( name );
      continue;
    }
    qCWarning( lcApp ) << "SetAside cannot copy" << qPrintable( name ) << "into" << qPrintable( LogText::ownPath( entry_path ) ) << "-- nothing set aside";
    drop_copies( copied );
    QDir().rmdir( entry_path );
    QDir().rmdir( root );
    return std::nullopt;
  }

  // One rename per file, inside one data folder: each file is at every moment either in its place or in the entry.
  QStringList moved;
  for( const QString& name : std::as_const( present ) )
  {
    if( rename_file( data_folder + QLatin1Char( '/' ) + name, entry_path + QLatin1Char( '/' ) + name ) )
    {
      moved.append( name );
      continue;
    }
    qCWarning( lcApp ) << "SetAside cannot move" << qPrintable( name ) << "into" << qPrintable( LogText::ownPath( entry_path ) ) << "-- the group goes back";
    // All or none: what went comes back. A file that cannot stays in the entry, which Settings lists: never neither here nor there.
    for( const QString& back : std::as_const( moved ) )
    {
      if( !rename_file( entry_path + QLatin1Char( '/' ) + back, data_folder + QLatin1Char( '/' ) + back ) )
        qCWarning( lcApp ) << "SetAside cannot put" << qPrintable( back ) << "back -- it stays in" << qPrintable( LogText::ownPath( entry_path ) );
    }
    drop_copies( copied );
    QDir().rmdir( entry_path ); // only when empty
    QDir().rmdir( root );
    return std::nullopt;
  }
  qCDebug( lcApp ) << "SetAside:" << ( moved + copied ).join( QStringLiteral( ", " ) ) << "set aside in" << qPrintable( LogText::ownPath( entry_path ) )
                   << ( copied.isEmpty() ? "" : "-- the copied ones stay in place too" );
  return entry;
}

QList<SetAsideEntry> SetAside::entries( const QString& data_folder )
{
  QList<SetAsideEntry> listed;
  const QFileInfoList folders = QDir( rootOf( data_folder ) ).entryInfoList( QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden, QDir::Name );
  for( const QFileInfo& folder : folders )
  {
    if( folder.isSymLink() )
      continue; // SetAside never makes a link
    const auto parsed = parseEntryName( folder.fileName() );
    if( !parsed.has_value() )
      continue; // not ours: never listed, never touched
    SetAsideEntry entry;
    entry.name = folder.fileName();
    entry.reason = parsed->first;
    entry.when = parsed->second;
    // Sizes only: no file in it is opened.
    QDirIterator files( folder.filePath(), QDir::Files | QDir::Hidden | QDir::NoSymLinks, QDirIterator::Subdirectories );
    while( files.hasNext() )
      entry.bytes += files.nextFileInfo().size();
    listed.append( entry );
  }
  std::stable_sort( listed.begin(), listed.end(), []( const SetAsideEntry& a, const SetAsideEntry& b ) { return a.when < b.when; } );
  return listed;
}

bool SetAside::remove( const QString& data_folder, const QString& entry_name )
{
  // A name SetAside makes holds no separator and no "..": the regular expression admits digits, letters and '-' only.
  if( !parseEntryName( entry_name ).has_value() )
    return false;
  const QString root = rootOf( data_folder );
  const QString entry_path = root + QLatin1Char( '/' ) + entry_name;
  const QFileInfo entry_info( entry_path );
  if( !entry_info.exists() || entry_info.isSymLink() || !entry_info.isDir() )
    return false;
  // Still inside set-aside/ once every link on the way is resolved.
  const QString canonical_root = QFileInfo( root ).canonicalFilePath();
  if( canonical_root.isEmpty() || !entry_info.canonicalFilePath().startsWith( canonical_root + QLatin1Char( '/' ) ) )
    return false;
  // QDir::removeRecursively() removes a link inside as a link, never what it names (TestSetAside proves it on each system).
  if( !QDir( entry_path ).removeRecursively() )
  {
    qCWarning( lcApp ) << "SetAside could not delete all of" << qPrintable( LogText::ownPath( entry_path ) );
    return false;
  }
  qCDebug( lcApp ) << "SetAside deleted" << qPrintable( entry_name ) << "as the person asked";
  QDir().rmdir( root ); // the folder goes with its last entry
  return true;
}
