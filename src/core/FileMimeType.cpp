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

#include "FileMimeType.h"

#include <QFile>
#include <QFileInfo>
#include <QMimeDatabase>

QString FileMimeType::nameOf( const QFileInfo& file )
{
  const QMimeDatabase mime_database;
  if( !file.filePath().startsWith( QLatin1StringView( "content://" ) ) )
    return mime_database.mimeTypeForFile( file ).name();
  QFile document( file.filePath() );
  return mime_database.mimeTypeForFileNameAndData( file.fileName(), &document ).name();
}
