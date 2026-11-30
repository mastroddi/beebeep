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

#include "SilentTrayBalloon.h"

#ifndef NOMINMAX
#define NOMINMAX // windows.h's min/max macros would break any std::min after it
#endif
#include <windows.h> // before shellapi.h, which needs its types

#include <shellapi.h>

#include <cwchar>
#include <string>

namespace
{

// What Qt 6.12's qwindowssystemtrayicon.cpp uses: its window's title and the icon's number.
constexpr const wchar_t* c_qtTrayWindowTitle = L"QTrayIconMessageWindow";
constexpr UINT c_qtTrayIconId = 0;
constexpr UINT c_balloonTimeoutMsecs = 10000; // showMessage()'s own default

BOOL CALLBACK findQtTrayWindow( HWND window, LPARAM result )
{
  wchar_t title[64] = {};
  if( GetWindowTextW( window, title, 64 ) > 0 && std::wcscmp( title, c_qtTrayWindowTitle ) == 0 )
  {
    *reinterpret_cast<HWND*>( result ) = window;
    return FALSE; // found: stop
  }
  return TRUE;
}

/**
 * @brief BeeBEEP's own icon at the size of a large icon, from the executable's resources; null where it has none (a test runner).
 *
 * Shared (LR_SHARED): Windows keeps it for the process, so the handle the
 * balloon was given outlives the balloon and is never destroyed here.
 */
HICON applicationIcon()
{
  static const HICON icon = static_cast<HICON>( LoadImageW( GetModuleHandleW( nullptr ), L"IDI_ICON1", IMAGE_ICON,
                                                            GetSystemMetrics( SM_CXICON ), GetSystemMetrics( SM_CYICON ), LR_DEFAULTCOLOR | LR_SHARED ) );
  return icon;
}

/** @brief Copies text into a fixed field, cut to fit as showMessage() does. */
template<size_t N>
void copyLimited( wchar_t ( &field )[N], const QString& text )
{
  const std::wstring source = text.toStdWString();
  wcsncpy_s( field, N, source.c_str(), _TRUNCATE );
}

} // anonymous namespace

bool SilentTrayBalloon::show( const QString& title, const QString& text )
{
  HWND window = nullptr;
  EnumThreadWindows( GetCurrentThreadId(), findQtTrayWindow, reinterpret_cast<LPARAM>( &window ) );
  if( !window )
    return false;

  NOTIFYICONDATAW data = {};
  data.cbSize = sizeof( data );
  data.hWnd = window;
  data.uID = c_qtTrayIconId;
  data.uFlags = NIF_INFO | NIF_SHOWTIP;
  data.uTimeout = c_balloonTimeoutMsecs;
  // BeeBEEP's own icon, large, where the executable has one: Windows' blue information mark said nothing of who wrote.
  const HICON icon = applicationIcon();
  if( icon )
  {
    data.dwInfoFlags = NIIF_USER | NIIF_LARGE_ICON | NIIF_NOSOUND;
    data.hBalloonIcon = icon;
  }
  else
  {
    data.dwInfoFlags = NIIF_INFO | NIIF_NOSOUND;
  }
  copyLimited( data.szInfoTitle, title );
  // An empty text would show nothing at all: showMessage() puts a space there too.
  copyLimited( data.szInfo, text.isEmpty() && !title.isEmpty() ? QStringLiteral( " " ) : text );
  return Shell_NotifyIconW( NIM_MODIFY, &data ) != FALSE;
}
