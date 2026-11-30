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

#include "LegacyFolderFile.h"

#include <QFileInfo>

bool LegacyFolderFile::isRegularFileInside( const QString& path, const QString& folder )
{
  if( path.isEmpty() || folder.isEmpty() )
    return false;
  const QFileInfo info( path );
  if( info.isSymLink() || info.isShortcut() || info.isJunction() || !info.isFile() )
    return false;
  const QString root = QFileInfo( folder ).canonicalFilePath();
  const QString canonical = info.canonicalFilePath();
  if( root.isEmpty() || canonical.isEmpty() )
    return false;
#if defined( Q_OS_WIN ) || defined( Q_OS_MACOS )
  constexpr Qt::CaseSensitivity c_case = Qt::CaseInsensitive;
#else
  constexpr Qt::CaseSensitivity c_case = Qt::CaseSensitive;
#endif
  return canonical.startsWith( root.endsWith( QLatin1Char( '/' ) ) ? root : root + QLatin1Char( '/' ), c_case );
}
