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

#include "ExecutableFolder.h"

#include <QCoreApplication>
#include <QFileInfo>

#include <iterator>

#if defined( Q_OS_WIN )
#include <windows.h>
#elif defined( Q_OS_MACOS )
#include <mach-o/dyld.h>
#endif

namespace ExecutableFolder
{

QString path()
{
  QString executable;
#if defined( Q_OS_WIN )
  wchar_t buffer[32768];
  const DWORD length = GetModuleFileNameW( nullptr, buffer, static_cast<DWORD>( std::size( buffer ) ) );
  if( length > 0 && length < std::size( buffer ) )
    executable = QString::fromWCharArray( buffer, static_cast<qsizetype>( length ) );
#elif defined( Q_OS_MACOS )
  char buffer[4096];
  uint32_t size = sizeof( buffer );
  if( _NSGetExecutablePath( buffer, &size ) == 0 )
    executable = QString::fromLocal8Bit( buffer );
#elif defined( Q_OS_LINUX ) || defined( Q_OS_ANDROID )
  executable = QFileInfo( QStringLiteral( "/proc/self/exe" ) ).symLinkTarget();
#endif
  if( !executable.isEmpty() )
  {
    const QFileInfo info( executable );
    const QString canonical = info.canonicalPath();
    return canonical.isEmpty() ? info.absolutePath() : canonical;
  }
  return QCoreApplication::instance() != nullptr ? QCoreApplication::applicationDirPath() : QString();
}

} // namespace ExecutableFolder
