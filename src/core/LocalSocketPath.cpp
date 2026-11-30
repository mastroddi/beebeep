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

#include "LocalSocketPath.h"

#include <QStandardPaths>

namespace LocalSocketPath
{

bool fits( const QString& path )
{
  const qsizetype separator = path.lastIndexOf( QLatin1Char( '/' ) );
  const QString folder = separator < 0 ? QString() : path.left( separator );
  return path.toUtf8().size() <= c_maxPathBytes && folder.toUtf8().size() <= c_maxFolderBytes;
}

QString runtimeFolder()
{
  return QStandardPaths::writableLocation( QStandardPaths::RuntimeLocation );
}

QString serverName( const QString& token )
{
#if defined( Q_OS_WIN )
  return token;
#else
  const QString folder = runtimeFolder();
  if( folder.isEmpty() )
    return token;
  const QString path = folder + QLatin1Char( '/' ) + token;
  return fits( path ) ? path : token;
#endif
}

} // namespace LocalSocketPath
