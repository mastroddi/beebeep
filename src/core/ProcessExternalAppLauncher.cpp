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


#include "ProcessExternalAppLauncher.h"
#include "Log.h"
#include "LogText.h"

#include <QProcess>

bool ProcessExternalAppLauncher::launch( const QString& program, const QStringList& arguments, const QProcessEnvironment& environment, const QString& working_directory )
{
#if QT_CONFIG( process )
  QProcess process;
  process.setProgram( program );
  process.setArguments( arguments );
  process.setProcessEnvironment( environment );
  process.setWorkingDirectory( working_directory );
  process.setStandardInputFile( QProcess::nullDevice() );
  process.setStandardOutputFile( QProcess::nullDevice() );
  process.setStandardErrorFile( QProcess::nullDevice() );
  qint64 pid = 0;
  if( !process.startDetached( &pid ) )
  {
    qCWarning( lcPlugins ) << "ProcessExternalAppLauncher could not start" << LogText::ownPath( program ) << "--" << process.errorString();
    return false;
  }
  qCDebug( lcPlugins ) << "ProcessExternalAppLauncher started" << program << "as pid" << pid;
  return true;
#else
  Q_UNUSED( arguments )
  Q_UNUSED( environment )
  Q_UNUSED( working_directory )
  qCWarning( lcPlugins ) << "ProcessExternalAppLauncher could not start" << LogText::ownPath( program ) << "-- this platform starts no other process";
  return false;
#endif
}
