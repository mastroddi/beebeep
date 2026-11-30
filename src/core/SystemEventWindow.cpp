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

#include "SystemEventWindow.h"
#include "Log.h"

#include <QCoreApplication>
#include <QThread>
#include <qt_windows.h>

namespace
{

constexpr const wchar_t* c_windowClassName = L"BeeBEEPSystemEventWindow";
constexpr const wchar_t* c_windowTitle = L"BeeBEEP system events";

} // anonymous namespace

SystemEventWindow::SystemEventWindow( QObject* parent )
  : QObject( parent )
{
  setObjectName( "SystemEventWindow" );
  Q_ASSERT_X( QThread::currentThread() == QCoreApplication::instance()->thread(), "SystemEventWindow",
              "must be created on the main thread, whose event dispatcher pumps its messages" );

  const HINSTANCE module_instance = ::GetModuleHandleW( nullptr );

  WNDCLASSEXW window_class = {};
  window_class.cbSize = sizeof( window_class );
  window_class.hInstance = module_instance;
  window_class.lpszClassName = c_windowClassName;
  window_class.lpfnWndProc = []( HWND window_handle, UINT message, WPARAM w_param, LPARAM l_param ) -> LRESULT
  {
    if( message == WM_NCCREATE )
    {
      const auto* create_struct = reinterpret_cast<const CREATESTRUCTW*>( l_param );
      ::SetWindowLongPtrW( window_handle, GWLP_USERDATA, reinterpret_cast<LONG_PTR>( create_struct->lpCreateParams ) );
    }
    else if( auto* owner = reinterpret_cast<SystemEventWindow*>( ::GetWindowLongPtrW( window_handle, GWLP_USERDATA ) ) )
    {
      qintptr result = 0;
      if( owner->handleMessage( message, w_param, l_param, &result ) )
        return result;
    }
    return ::DefWindowProcW( window_handle, message, w_param, l_param );
  };

  // Registered once per process and never unregistered: every instance
  // shares the same procedure, so a second registration failing with
  // ERROR_CLASS_ALREADY_EXISTS is expected, not an error.
  if( !::RegisterClassExW( &window_class ) && ::GetLastError() != ERROR_CLASS_ALREADY_EXISTS )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "failed to register its window class, error" << ::GetLastError()
                       << "-- no OS lifecycle notification will be received";
    return;
  }

  // No parent (not HWND_MESSAGE) and no WS_VISIBLE: a hidden top-level
  // window, which is what the broadcasts are delivered to.
  HWND window_handle = ::CreateWindowExW( WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, c_windowClassName, c_windowTitle, WS_POPUP,
                                          0, 0, 0, 0, nullptr, nullptr, module_instance, this );
  if( !window_handle )
  {
    qCWarning( lcApp ) << qPrintable( objectName() ) << "failed to create its hidden window, error" << ::GetLastError()
                       << "-- no OS lifecycle notification will be received";
    return;
  }

  mp_windowHandle = window_handle;
  QCoreApplication::instance()->installNativeEventFilter( this );
  qCDebug( lcApp ) << qPrintable( objectName() ) << "created its hidden top-level window" << Qt::hex << nativeHandle();
}

SystemEventWindow::~SystemEventWindow()
{
  if( !mp_windowHandle )
    return;

  if( QCoreApplication* p_app = QCoreApplication::instance() )
    p_app->removeNativeEventFilter( this );

  // Detached first: DestroyWindow() still sends messages (WM_DESTROY,
  // WM_NCDESTROY), which must not reach a half-destroyed QObject.
  HWND window_handle = static_cast<HWND>( mp_windowHandle );
  ::SetWindowLongPtrW( window_handle, GWLP_USERDATA, 0 );
  ::DestroyWindow( window_handle );
}

bool SystemEventWindow::isValid() const noexcept
{
  return mp_windowHandle != nullptr;
}

quintptr SystemEventWindow::nativeHandle() const noexcept
{
  return reinterpret_cast<quintptr>( mp_windowHandle );
}

bool SystemEventWindow::handleMessage( unsigned int message, quintptr w_param, qintptr l_param, qintptr* result )
{
  switch( message )
  {
  case WM_POWERBROADCAST:
    // TRUE is the only meaningful answer: nothing here ever holds a suspend
    // back (see SystemPowerWatcher's class comment).
    *result = TRUE;
    if( w_param == PBT_APMSUSPEND )
      emit powerSuspending();
    else if( w_param == PBT_APMRESUMEAUTOMATIC )
      emit powerResumedAutomatically();
    else if( w_param == PBT_APMRESUMESUSPEND )
      emit powerResumedByUser();
    return true;

  case WM_CLOSE:
    // See the class comment: the default procedure would destroy the window.
    qCDebug( lcApp ) << qPrintable( objectName() ) << "received WM_CLOSE -- keeping its hidden window alive";
    *result = 0;
    emit closeRequested();
    return true;

  case WM_QUERYENDSESSION:
    qCDebug( lcApp ) << qPrintable( objectName() ) << "received WM_QUERYENDSESSION, flags" << Qt::hex << static_cast<quint32>( l_param );
    emit sessionEndQueried( ( l_param & ENDSESSION_CLOSEAPP ) != 0 );
    *result = TRUE; // never a veto, and nothing ends yet: see the class comment
    return true;

  case WM_ENDSESSION:
    qCDebug( lcApp ) << qPrintable( objectName() ) << "received WM_ENDSESSION, ending" << ( w_param != FALSE )
                     << "flags" << Qt::hex << static_cast<quint32>( l_param );
    onEndSession( w_param != FALSE, l_param );
    *result = 0;
    return true;

  default:
    return false;
  }
}

bool SystemEventWindow::nativeEventFilter( const QByteArray& event_type, void* message, qintptr* result )
{
  Q_UNUSED( result )
  if( event_type != "windows_generic_MSG" || !message )
    return false;

  // This window's own messages never come through here (its procedure is
  // ours); the check keeps one message from being handled twice anyway.
  const auto* msg = static_cast<const MSG*>( message );
  if( msg->message != WM_ENDSESSION || !mp_windowHandle || msg->hwnd == static_cast<HWND>( mp_windowHandle ) )
    return false;

  qCDebug( lcApp ) << qPrintable( objectName() ) << "saw WM_ENDSESSION on another window of this process, ending" << ( msg->wParam != FALSE )
                   << "flags" << Qt::hex << static_cast<quint32>( msg->lParam );
  onEndSession( msg->wParam != FALSE, msg->lParam );
  return false;
}

void SystemEventWindow::onEndSession( bool ending, qintptr l_param )
{
  if( ending )
    emit sessionEnding( ( l_param & ENDSESSION_CLOSEAPP ) != 0 );
  else
    emit sessionEndCancelled();
}
