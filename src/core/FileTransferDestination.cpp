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

#include "FileTransferDestination.h"
#include "Log.h"
#include "LogText.h"
#include "RemoteFileName.h"

#include <QDir>
#include <QFileInfo>
#include <QUuid>

namespace
{
constexpr int c_maxNumberedAttempts = 999; // generous, but never an unbounded loop against a pathological directory
}

namespace
{

/** @brief candidate_path when it names an entry right inside folder_path, both canonical; empty otherwise. */
[[nodiscard]] QString insideOrEmpty( const QString& folder_path, const QString& candidate_path )
{
  const QString folder = QFileInfo( folder_path ).canonicalFilePath();
  const QFileInfo candidate( candidate_path );
  if( folder.isEmpty() || QFileInfo( candidate.absolutePath() ).canonicalFilePath() != folder )
  {
    qCWarning( lcCore ) << "FileTransferDestination: refusing" << qPrintable( LogText::path( candidate_path ) ) << "-- not inside" << qPrintable( LogText::path( folder_path ) );
    return QString();
  }
  return candidate_path;
}

/** @brief True when candidate_path is free: neither the file nor a download's partial of it is there. */
[[nodiscard]] bool isFree( const QString& candidate_path )
{
  return !QFileInfo::exists( candidate_path ) && !QFileInfo::exists( FileTransferDestination::partialPathFor( candidate_path ) );
}

} // anonymous namespace

QString FileTransferDestination::uniquePath( const QString& folder_path, const QString& file_name )
{
  // Again here, whoever the caller: the name may be a peer's, or a record's from before names were made safe on arrival.
  const QString safe_file_name = RemoteFileName::sanitized( file_name );
  const QDir folder( folder_path );

  // Split before the last '.' (a leading one never counts, so a dotfile
  // like ".bashrc" is never mistaken for a bare extension): a base name
  // routinely holds dots of its own ("debian-13.6.0-amd64-netinst.iso").
  // **Deliberately** one exception: a "tar" component right before the
  // last one stays with the extension, so "archive.tar.gz" (or .xz, .zst,
  // ...) becomes "archive (1).tar.gz", still recognizable as a tarball.
  int dot_index = safe_file_name.lastIndexOf( QLatin1Char( '.' ) );
  if( dot_index > 0 )
  {
    const int previous_dot_index = safe_file_name.lastIndexOf( QLatin1Char( '.' ), dot_index - 1 );
    if( previous_dot_index > 0
        && QStringView( safe_file_name ).mid( previous_dot_index + 1, dot_index - previous_dot_index - 1 ).compare( QLatin1String( "tar" ), Qt::CaseInsensitive ) == 0 )
      dot_index = previous_dot_index;
  }
  const QString base = ( dot_index > 0 ) ? safe_file_name.left( dot_index ) : safe_file_name;
  const QString rest = ( dot_index > 0 ) ? safe_file_name.mid( dot_index ) : QString();

  QString candidate_path = folder.filePath( safe_file_name );
  if( isFree( candidate_path ) )
    return insideOrEmpty( folder_path, candidate_path );

  for( int attempt = 1; attempt <= c_maxNumberedAttempts; ++attempt )
  {
    candidate_path = folder.filePath( base + QStringLiteral( " (%1)" ).arg( attempt ) + rest );
    if( isFree( candidate_path ) )
      return insideOrEmpty( folder_path, candidate_path );
  }

  // Every numbered name up to the cap is taken -- something is already
  // very wrong with this folder. A short random suffix, deliberately not
  // itself re-checked for collision, guarantees this function still
  // terminates rather than looping forever or refusing to save the file.
  return insideOrEmpty( folder_path, folder.filePath( base + QStringLiteral( " (%1)" ).arg( QUuid::createUuid().toString( QUuid::WithoutBraces ).left( 8 ) ) + rest ) );
}

QString FileTransferDestination::partialPathFor( const QString& final_path )
{
  return final_path + c_partialSuffix;
}

bool FileTransferDestination::isPartialPath( const QString& path )
{
  return path.size() > c_partialSuffix.size() && path.endsWith( c_partialSuffix ) && !path.endsWith( QLatin1Char( '/' ) + c_partialSuffix );
}

QString FileTransferDestination::finalPathOf( const QString& partial_path )
{
  return isPartialPath( partial_path ) ? partial_path.chopped( c_partialSuffix.size() ) : QString();
}
