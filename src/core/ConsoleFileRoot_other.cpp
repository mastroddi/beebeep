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

#include <QFileInfo>

QString ConsoleFileRoot::realPath( const QString& absolute_path )
{
  return QFileInfo( absolute_path ).canonicalFilePath();
}

QString ConsoleFileRoot::realPathOfRegularFile( const QString& absolute_path, QStringList* all_names )
{
  // A hard link cannot be told from the file here: no name is ever listed.
  if( all_names )
    all_names->clear();
  const QFileInfo path_info( absolute_path );
  const QString canonical_path = path_info.canonicalFilePath();
  return canonical_path.isEmpty() || !path_info.isFile() ? QString() : canonical_path;
}
