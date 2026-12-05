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


#include "SavedFileIdentity.h"

#include <QFileInfo>
#include <QTimeZone>

qint64 SavedFileIdentity::modifiedMsecsOf( const QString& path )
{
  const QFileInfo info( path );
  return info.isFile() ? info.lastModified( QTimeZone::UTC ).toMSecsSinceEpoch() : 0;
}

bool SavedFileIdentity::isStillTheSavedFile( const QString& path, FileSizeType size, qint64 modified_msecs, const QString& file_id )
{
  if( path.isEmpty() )
    return false;
  const QFileInfo info( path );
  if( !info.isFile() || static_cast<FileSizeType>( info.size() ) != size )
    return false;
  if( modified_msecs != 0 && info.lastModified( QTimeZone::UTC ).toMSecsSinceEpoch() != modified_msecs )
    return false;
  return file_id.isEmpty() || fileIdOf( path ) == file_id;
}
