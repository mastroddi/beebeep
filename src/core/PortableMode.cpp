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

#include "PortableMode.h"
#include "FolderAccess.h"

#include <QCoreApplication>
#include <QDir>

namespace PortableMode
{

QString detect()
{
#if defined( Q_OS_MACOS ) || defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return QString();
#else
  const QString exe_dir = QCoreApplication::applicationDirPath();
  if( exe_dir.isEmpty() )
    return QString();

#if defined( Q_OS_WIN )
  static const char* const c_programFilesEnvVars[] = { "ProgramFiles", "ProgramFiles(x86)", "ProgramW6432" };
  for( const char* env_var : c_programFilesEnvVars )
  {
    const QString program_files = qEnvironmentVariable( env_var );
    if( !program_files.isEmpty() && exe_dir.startsWith( program_files, Qt::CaseInsensitive ) )
      return QString();
  }
#endif

  if( !FolderAccess::isWritable( exe_dir ) )
    return QString();

  // Named after the application, so two executables sharing one folder --
  // `beebeep` and `beebeep-relay` next to each other on a stick, or in a
  // build directory -- get one data folder each instead of fighting over
  // the same database (SingleInstanceGuard keys on this very path). The GUI
  // keeps the "beebeep-data" name it always had, so nothing existing moves.
  const QString application_name = QCoreApplication::applicationName().toLower();
  const QString data_folder_name = application_name.isEmpty() ? QStringLiteral( "beebeep-data" )
                                                              : application_name + QStringLiteral( "-data" );
  const QString data_dir = QDir( exe_dir ).filePath( data_folder_name );
  if( !QDir().mkpath( data_dir ) )
    return QString();

  return data_dir;
#endif
}

} // namespace PortableMode
