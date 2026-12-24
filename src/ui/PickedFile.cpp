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

#include "PickedFile.h"
#include "LogText.h"

#include <QFile>
#include <QSaveFile>

namespace PickedFile
{

QString pathOf( const QUrl& url )
{
  return url.isLocalFile() ? url.toLocalFile() : url.toString( QUrl::FullyEncoded );
}

QUrl urlOf( const QString& path )
{
  return isContentAddress( path ) ? QUrl( path ) : QUrl::fromLocalFile( path );
}

bool isContentAddress( const QString& path ) noexcept
{
  return path.startsWith( QLatin1StringView( "content://" ) );
}

bool write( const QUrl& url, const QByteArray& bytes, QString* error_text )
{
  const auto fail = [ error_text ]( const QString& reason )
  {
    if( error_text )
      *error_text = reason;
    return false;
  };

  const QString path = pathOf( url );
  if( path.isEmpty() )
    return fail( QStringLiteral( "no file was chosen" ) );

  if( isContentAddress( path ) )
  {
    QFile document( path );
    if( !document.open( QIODevice::WriteOnly ) )
      return fail( document.errorString() );
    if( document.write( bytes ) != bytes.size() || !document.flush() )
      return fail( document.errorString() );
    // Android opens a document as it is: what a longer one held would stay after the new bytes. Not every provider can
    // cut, and then there was nothing to cut: the size it knows says which of the two it is.
    if( !document.resize( bytes.size() ) && document.size() > bytes.size() )
      return fail( QStringLiteral( "the end of the earlier file could not be cut: " ) + document.errorString() );
    document.close();
    return document.error() == QFileDevice::NoError || fail( document.errorString() );
  }

  QSaveFile file( path );
  if( !file.open( QIODevice::WriteOnly ) || file.write( bytes ) != bytes.size() || !file.commit() )
    return fail( file.errorString() );
  return true;
}

QString shownInLog( const QUrl& url )
{
  return url.isLocalFile() ? LogText::path( url.toLocalFile() ) : url.scheme();
}

} // namespace PickedFile
