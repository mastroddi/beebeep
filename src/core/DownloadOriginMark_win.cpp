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


#include "DownloadOriginMark.h"
#include "Log.h"
#include "WindowsLongPath.h"

#include <QMutex>
#include <QMutexLocker>
#include <QSet>

#include <windows.h>

namespace
{

constexpr char c_zoneStream[] = "[ZoneTransfer]\r\nZoneId=3\r\n";

/** @brief True the first time this run meets error: a stick without streams fails the same way at every file. */
bool isFirstFailureOf( DWORD error )
{
  static QMutex s_mutex;
  static QSet<DWORD> s_errorsLogged;
  const QMutexLocker locker( &s_mutex );
  if( s_errorsLogged.contains( error ) )
    return false;
  s_errorsLogged.insert( error );
  return true;
}

} // anonymous namespace

bool DownloadOriginMark::markFromOutside( const QString& path )
{
  const QString stream_path = WindowsLongPath::of( path ) + QStringLiteral( ":Zone.Identifier" );
  const HANDLE file = CreateFileW( reinterpret_cast<LPCWSTR>( stream_path.utf16() ), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr );
  bool written = false;
  DWORD failure = ERROR_SUCCESS;
  if( file != INVALID_HANDLE_VALUE )
  {
    DWORD bytes = 0;
    const DWORD size = static_cast<DWORD>( sizeof( c_zoneStream ) - 1 );
    written = WriteFile( file, c_zoneStream, size, &bytes, nullptr ) && bytes == size;
    if( !written )
      failure = GetLastError();
    CloseHandle( file );
  }
  else
    failure = GetLastError();
  if( !written && isFirstFailureOf( failure ) )
    qCWarning( lcCore ) << "DownloadOriginMark cannot mark received files as come from outside: Windows error" << failure
                        << qPrintable( qt_error_string( static_cast<int>( failure ) ) ) << "-- kept unmarked; each error logged once per run";
  return written;
}
