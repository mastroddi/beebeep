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

#include <QFile>

#include <sys/stat.h>

QString SavedFileIdentity::fileIdOf( const QString& path )
{
  struct stat file_stat{};
  if( path.isEmpty() || ::stat( QFile::encodeName( path ).constData(), &file_stat ) != 0 )
    return QString();
  return QString::number( static_cast<quint64>( file_stat.st_dev ) ) + QLatin1Char( ':' ) + QString::number( static_cast<quint64>( file_stat.st_ino ) );
}
