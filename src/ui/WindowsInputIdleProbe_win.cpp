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

#include "WindowsInputIdleProbe.h"
#include "Log.h"

#include <QCoreApplication>
#include <QThread>

#ifndef NOMINMAX
#define NOMINMAX // windows.h's min/max macros would break any std::min after it
#endif
#include <windows.h>
#include <wtsapi32.h>

#include <algorithm>

namespace
{
const wchar_t* const c_windowClassName = L"BeeBEEPInputIdleProbe";
/** HID usage page and usage of a mouse. */
constexpr USHORT c_genericDesktopPage = 0x01;
constexpr USHORT c_mouseUsage = 0x02;
}

WindowsInputIdleProbe::WindowsInputIdleProbe( QObject* parent )
 : InputIdleProbe( parent )
{
  setObjectName( QStringLiteral( "WindowsInputIdleProbe" ) );
  Q_ASSERT_X( QThread::currentThread() == QCoreApplication::instance()->thread(), "WindowsInputIdleProbe",
              "must be created on the main thread, whose event dispatcher pumps its messages" );
  m_deadline.setSingleShot( true );
  connect( &m_deadline, &QTimer::timeout, this, &WindowsInputIdleProbe::arm );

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
    else if( auto* owner = reinterpret_cast<WindowsInputIdleProbe*>( ::GetWindowLongPtrW( window_handle, GWLP_USERDATA ) ) )
    {
      if( owner->handleMessage( message, w_param ) )
        return 0;
    }
    return ::DefWindowProcW( window_handle, message, w_param, l_param );
  };
  // Registered once per process: a second instance's ERROR_CLASS_ALREADY_EXISTS is expected.
  if( !::RegisterClassExW( &window_class ) && ::GetLastError() != ERROR_CLASS_ALREADY_EXISTS )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "failed to register its window class, error" << ::GetLastError() << "-- no Away by itself";
    return;
  }
  // Message-only: never shown, receives what is sent to it -- the session's changes and raw input both are.
  HWND window_handle = ::CreateWindowExW( 0, c_windowClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, module_instance, this );
  if( !window_handle )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "failed to create its window, error" << ::GetLastError() << "-- no Away by itself";
    return;
  }
  mp_windowHandle = window_handle;
  if( !::WTSRegisterSessionNotification( window_handle, NOTIFY_FOR_THIS_SESSION ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "cannot hear the screen lock, error" << ::GetLastError() << "-- Away only after the minutes";
}

WindowsInputIdleProbe::~WindowsInputIdleProbe()
{
  if( !mp_windowHandle )
    return;
  watchTheMouse( false );
  HWND window_handle = static_cast<HWND>( mp_windowHandle );
  ::WTSUnRegisterSessionNotification( window_handle );
  // Detached first: DestroyWindow() still sends messages, which must not reach a half-destroyed QObject.
  ::SetWindowLongPtrW( window_handle, GWLP_USERDATA, 0 );
  ::DestroyWindow( window_handle );
}

bool WindowsInputIdleProbe::isIdle() const
{
  return m_idle;
}

quintptr WindowsInputIdleProbe::nativeHandle() const noexcept
{
  return reinterpret_cast<quintptr>( mp_windowHandle );
}

bool WindowsInputIdleProbe::isWatchingTheMouse() const noexcept
{
  return m_watchingTheMouse;
}

void WindowsInputIdleProbe::watch( qint64 idle_after_msecs )
{
  m_idleAfterMsecs = std::max<qint64>( idle_after_msecs, 0 );
  if( m_idleAfterMsecs == 0 )
  {
    m_deadline.stop();
    if( !m_locked )
      becomeInUse( "no wait" );
    return;
  }
  if( !m_idle )
    arm();
}

void WindowsInputIdleProbe::noteInput()
{
  m_notedInputTick = ::GetTickCount64();
  if( !m_locked )
    becomeInUse( "BeeBEEP made active" );
}

qint64 WindowsInputIdleProbe::msecsSinceInput() const
{
  LASTINPUTINFO last_input = {};
  last_input.cbSize = sizeof( last_input );
  qint64 since = 0;
  if( ::GetLastInputInfo( &last_input ) )
    since = static_cast<DWORD>( ::GetTickCount() - last_input.dwTime ); // 32-bit ticks: the difference wraps right
  if( m_notedInputTick != 0 )
    since = std::min<qint64>( since, static_cast<qint64>( ::GetTickCount64() - m_notedInputTick ) );
  return since;
}

void WindowsInputIdleProbe::arm()
{
  if( m_idleAfterMsecs == 0 || m_idle )
    return;
  const qint64 left = m_idleAfterMsecs - msecsSinceInput();
  if( left <= 0 )
    becomeIdle( "no input" );
  else
    m_deadline.start( std::chrono::milliseconds( left ) );
}

void WindowsInputIdleProbe::becomeIdle( const char* why )
{
  m_deadline.stop();
  watchTheMouse( true );
  if( m_idle )
    return;
  m_idle = true;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "idle:" << why;
  emit idleChanged();
}

void WindowsInputIdleProbe::becomeInUse( const char* why )
{
  watchTheMouse( false );
  if( m_idle )
  {
    m_idle = false;
    qCDebug( lcUi ) << qPrintable( objectName() ) << "in use:" << why;
    emit idleChanged();
  }
  arm();
}

void WindowsInputIdleProbe::watchTheMouse( bool on )
{
  if( on == m_watchingTheMouse || !mp_windowHandle )
    return;
  RAWINPUTDEVICE device = {};
  device.usUsagePage = c_genericDesktopPage;
  device.usUsage = c_mouseUsage;
  device.dwFlags = on ? RIDEV_INPUTSINK : RIDEV_REMOVE;
  device.hwndTarget = on ? static_cast<HWND>( mp_windowHandle ) : nullptr;
  if( !::RegisterRawInputDevices( &device, 1, sizeof( device ) ) )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << ( on ? "cannot watch the mouse" : "cannot stop watching the mouse" ) << "error" << ::GetLastError();
    return;
  }
  m_watchingTheMouse = on;
}

bool WindowsInputIdleProbe::handleMessage( unsigned int message, quintptr w_param )
{
  switch( message )
  {
  case WM_INPUT:
    // Only the mouse is registered, and only while idle: its first move or click is the return.
    if( m_idle && !m_locked )
      becomeInUse( "the mouse" );
    return false; // the default procedure frees the input's data
  case WM_WTSSESSION_CHANGE:
    if( w_param == WTS_SESSION_LOCK )
    {
      m_locked = true;
      becomeIdle( "the screen is locked" );
    }
    else if( w_param == WTS_SESSION_UNLOCK )
    {
      m_locked = false;
      m_notedInputTick = ::GetTickCount64();
      becomeInUse( "the screen is unlocked" );
    }
    return true;
  default:
    return false;
  }
}
