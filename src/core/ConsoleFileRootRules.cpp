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

#include "ConsoleFileRootRules.h"
#include "ConsoleFileRoot.h"

ConsoleFileRootRules::ConsoleFileRootRules( const QString& data_folder, const QList<std::pair<QString, QString>>& secret_files )
  : m_dataFolder( data_folder ),
    m_secretFiles( secret_files )
{
}

ConsoleFileRootRefusal ConsoleFileRootRules::refusalOf( const ConsoleFileRoot& file_root, QString* error ) const
{
  if( file_root.contains( m_dataFolder ) )
  {
    if( error != nullptr )
      *error = QStringLiteral( "console file root %1: holds the data folder %2 -- a user connection could send its database and keys" )
                 .arg( file_root.folder(), m_dataFolder );
    return ConsoleFileRootRefusal::HoldsDataFolder;
  }

  for( const auto& [ path, what ] : m_secretFiles )
  {
    if( file_root.contains( path ) )
    {
      if( error != nullptr )
        *error = QStringLiteral( "console file root %1: holds %2 %3 -- a user connection could send it" ).arg( file_root.folder(), what, path );
      return ConsoleFileRootRefusal::HoldsSecretFile;
    }
  }
  return ConsoleFileRootRefusal::None;
}
