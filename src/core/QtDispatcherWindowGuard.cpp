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

#include "QtDispatcherWindowGuard.h"
#include "Log.h"

#include <qt_windows.h>

#include <atomic>
#include <cwchar>
#include <iterator>

namespace
{

constexpr const wchar_t* c_dispatcherClassPrefix = L"QEventDispatcherWin32_Internal_Widget";

// File-scope, not a member: a Win32 window procedure is a plain C function
// pointer with no way to carry state, and the patched window class is
// process-wide OS state anyway -- the same narrow exception
// ShutdownSignalHandler's POSIX signal pipe makes.
std::atomic<WNDPROC> g_qtDispatcherProcedure { nullptr };

LRESULT CALLBACK guardedDispatcherProcedure( HWND window_handle, UINT message, WPARAM w_param, LPARAM l_param )
{
  if( message == WM_CLOSE )
    return 0; // what DefWindowProc() would turn into DestroyWindow()

  return ::CallWindowProcW( g_qtDispatcherProcedure.load(), window_handle, message, w_param, l_param );
}

bool isQtDispatcherWindow( HWND window_handle )
{
  wchar_t class_name[ 128 ] = {};
  if( ::GetClassNameW( window_handle, class_name, static_cast<int>( std::size( class_name ) ) ) == 0 )
    return false;
  return std::wcsncmp( class_name, c_dispatcherClassPrefix, std::wcslen( c_dispatcherClassPrefix ) ) == 0;
}

} // anonymous namespace

int QtDispatcherWindowGuard::install()
{
  const DWORD own_process_id = ::GetCurrentProcessId();
  int protected_count = 0;

  // Message-only windows are not reached by EnumWindows(); FindWindowExW()
  // under HWND_MESSAGE walks them instead.
  HWND window_handle = nullptr;
  while( ( window_handle = ::FindWindowExW( HWND_MESSAGE, window_handle, nullptr, nullptr ) ) != nullptr )
  {
    DWORD process_id = 0;
    ::GetWindowThreadProcessId( window_handle, &process_id );
    if( process_id != own_process_id || !isQtDispatcherWindow( window_handle ) )
      continue;

    if( !g_qtDispatcherProcedure.load() )
    {
      // Every later dispatcher window of any thread is created with the
      // guarded procedure from here on.
      g_qtDispatcherProcedure = reinterpret_cast<WNDPROC>( ::GetClassLongPtrW( window_handle, GCLP_WNDPROC ) );
      ::SetClassLongPtrW( window_handle, GCLP_WNDPROC, reinterpret_cast<LONG_PTR>( &guardedDispatcherProcedure ) );
    }

    if( ::GetWindowLongPtrW( window_handle, GWLP_WNDPROC ) == reinterpret_cast<LONG_PTR>( g_qtDispatcherProcedure.load() ) )
    {
      ::SetWindowLongPtrW( window_handle, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>( &guardedDispatcherProcedure ) );
      ++protected_count;
    }
  }

  if( g_qtDispatcherProcedure.load() )
    qCDebug( lcApp ) << "QtDispatcherWindowGuard protects Qt's event dispatcher windows from WM_CLOSE --"
                     << protected_count << "existing window(s) subclassed now";
  else
    qCWarning( lcApp ) << "QtDispatcherWindowGuard found no Qt event dispatcher window -- WM_CLOSE (taskkill) can still"
                       << "break worker threads";

  return protected_count;
}
