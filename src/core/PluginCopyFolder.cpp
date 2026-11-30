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

#include "PluginCopyFolder.h"
#include "Log.h"
#include "LogText.h"

#include <QDir>
#include <QFile>
#include <QLockFile>
#include <QUuid>

#include <chrono>

namespace
{
  constexpr auto c_folderPrefix = "beebeep-plugins-";
  constexpr auto c_lockSuffix = ".lock";

  /** @brief A lock on folder_path, held by nobody else; null when another process holds it, or it cannot be written. */
  std::unique_ptr<QLockFile> takeLock( const QString& folder_path )
  {
    auto lock = std::make_unique<QLockFile>( folder_path + QLatin1String( c_lockSuffix ) );
    // Held for the process's whole life: no stale time, so only a gone process (or a pid now naming another program) frees it.
    lock->setStaleLockTime( std::chrono::milliseconds::zero() );
    return lock->tryLock( std::chrono::milliseconds::zero() ) ? std::move( lock ) : nullptr;
  }
}

PluginCopyFolder::PluginCopyFolder( const QString& parent_folder )
{
  sweep( parent_folder );
  const QString path = QDir( parent_folder ).filePath( QLatin1String( c_folderPrefix ) + QUuid::createUuid().toString( QUuid::WithoutBraces ) );
  auto lock = takeLock( path );
  if( !lock )
  {
    qCWarning( lcPlugins ) << "PluginCopyFolder cannot take the lock of" << LogText::ownPath( path );
    return;
  }
  if( !QDir().mkdir( path, QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner ) )
  {
    qCWarning( lcPlugins ) << "PluginCopyFolder cannot make" << LogText::ownPath( path );
    return;
  }
  mp_lock = std::move( lock );
  m_path = path;
}

PluginCopyFolder::~PluginCopyFolder()
{
  // Best effort: on Windows a library loaded from here is still mapped, and the next sweep finishes the work.
  if( !m_path.isEmpty() && !QDir( m_path ).removeRecursively() )
    qCDebug( lcPlugins ) << "PluginCopyFolder leaves" << LogText::ownPath( m_path ) << "to the next start: a library in it is still mapped";
}

int PluginCopyFolder::sweep( const QString& parent_folder )
{
  QDir parent( parent_folder );
  int removed = 0;
  const QStringList folders = parent.entryList( { QLatin1String( c_folderPrefix ) + QLatin1Char( '*' ) }, QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden );
  for( const QString& name : folders )
  {
    const QString path = parent.filePath( name );
    const auto lock = takeLock( path );
    if( !lock )
      continue; // a running BeeBEEP's
    if( QDir( path ).removeRecursively() )
    {
      ++removed;
      qCDebug( lcPlugins ) << "PluginCopyFolder removed" << LogText::ownPath( path ) << "left by an earlier run";
    }
  }
  return removed;
}
