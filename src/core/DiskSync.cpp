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

#include "DiskSync.h"

#include <QDir>
#include <QFile>

#if defined( Q_OS_WIN )
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace
{

#if !defined( Q_OS_WIN )
/** Syncs what path names, opened with flags; true when synced. */
bool syncPath( const QString& path, int flags )
{
  const int fd = ::open( QFile::encodeName( path ).constData(), flags | O_CLOEXEC );
  if( fd < 0 )
    return false;
#if defined( Q_OS_DARWIN )
  bool synced = ::fcntl( fd, F_FULLFSYNC ) == 0 || ::fsync( fd ) == 0;
#else
  bool synced = ::fsync( fd ) == 0;
#endif
  synced = ::close( fd ) == 0 && synced;
  return synced;
}
#endif

} // anonymous namespace

namespace DiskSync
{

bool file( const QString& path )
{
#if defined( Q_OS_WIN )
  const QString native = QDir::toNativeSeparators( path ); // Win32 takes '/' mostly, never under every prefix
  const HANDLE handle = ::CreateFileW( reinterpret_cast<const wchar_t*>( native.utf16() ), GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                                       nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr );
  if( handle == INVALID_HANDLE_VALUE )
    return false;
  const bool synced = ::FlushFileBuffers( handle ) != 0;
  ::CloseHandle( handle );
  return synced;
#else
  return syncPath( path, O_RDONLY );
#endif
}

bool folder( const QString& path )
{
#if defined( Q_OS_WIN )
  const QString native = QDir::toNativeSeparators( path );
  const DWORD attributes = ::GetFileAttributesW( reinterpret_cast<const wchar_t*>( native.utf16() ) );
  return attributes != INVALID_FILE_ATTRIBUTES && ( attributes & FILE_ATTRIBUTE_DIRECTORY ) != 0;
#else
  return syncPath( path, O_RDONLY | O_DIRECTORY );
#endif
}

} // namespace DiskSync
