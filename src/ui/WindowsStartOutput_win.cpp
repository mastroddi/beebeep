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

#include "WindowsStartOutput.h"
#include "StartRefusalText.h"

#include <QFile>

#ifndef NOMINMAX
#define NOMINMAX // windows.h's min/max macros would break any std::min after it
#endif
#include <windows.h>

WindowsStartOutput::WindowsStartOutput( Mode mode )
{
  const bool output_connected = isConnected( STD_OUTPUT_HANDLE );
  const bool error_connected = isConnected( STD_ERROR_HANDLE );
  if( mode == Mode::Terminal )
  {
    if( ( output_connected && error_connected ) || !AttachConsole( ATTACH_PARENT_PROCESS ) )
      return; // started with no terminal (a shortcut, Explorer): nothing to write to
    std::FILE* stream = nullptr;
    if( !output_connected )
      freopen_s( &stream, "CONOUT$", "w", stdout );
    if( !error_connected )
      freopen_s( &stream, "CONOUT$", "w", stderr );
    return;
  }

  if( error_connected )
    return;
  wchar_t folder[ MAX_PATH + 1 ] = {};
  wchar_t path[ MAX_PATH + 1 ] = {};
  if( GetTempPathW( MAX_PATH + 1, folder ) == 0 || GetTempFileNameW( folder, L"bee", 0, path ) == 0 )
    return;
  m_capturePath = QString::fromWCharArray( path );
  // The very stream std::cerr and Log's handler write to: both are caught, before the log file exists and after.
  if( _wfreopen_s( &mp_capture, path, L"w+b", stderr ) != 0 )
  {
    mp_capture = nullptr;
    QFile::remove( m_capturePath );
    return;
  }
  std::setvbuf( stderr, nullptr, _IONBF, 0 );
}

WindowsStartOutput::~WindowsStartOutput()
{
  if( mp_capture == nullptr )
    return;
  // Read back through the stream that wrote it ("w+b"): a second open of the same file, QFile's, read nothing while it was held.
  QByteArray captured;
  std::fflush( stderr );
  if( std::fseek( stderr, 0, SEEK_SET ) == 0 )
  {
    char chunk[ 4096 ];
    std::size_t read_bytes = 0;
    while( ( read_bytes = std::fread( chunk, 1, sizeof( chunk ), stderr ) ) > 0 )
      captured.append( chunk, static_cast<qsizetype>( read_bytes ) );
  }
  endCapture();
  const QString text = StartRefusalText::fromCapturedStderr( captured );
  if( text.isEmpty() )
    return;
  // Native, never a Qt dialog: the refusal may come before any application object. Ctrl+C copies a message box's text.
  MessageBoxW( nullptr, reinterpret_cast<const wchar_t*>( text.utf16() ), L"BeeBEEP", MB_OK | MB_ICONERROR | MB_SETFOREGROUND );
}

void WindowsStartOutput::startSucceeded()
{
  endCapture();
}

bool WindowsStartOutput::isConnected( unsigned long std_handle_id )
{
  const HANDLE handle = GetStdHandle( static_cast<DWORD>( std_handle_id ) );
  return handle != nullptr && handle != INVALID_HANDLE_VALUE && GetFileType( handle ) != FILE_TYPE_UNKNOWN;
}

void WindowsStartOutput::endCapture()
{
  if( mp_capture == nullptr )
    return;
  // As before: standard error reaches nothing, now through NUL rather than a stream that fails.
  std::FILE* null_stream = nullptr;
  _wfreopen_s( &null_stream, L"NUL", L"w", stderr );
  mp_capture = nullptr;
  QFile::remove( m_capturePath );
}
