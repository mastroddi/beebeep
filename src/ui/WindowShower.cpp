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
#include "WindowShower.h"
#include "Log.h"
#if defined( Q_OS_MACOS )
#include "MacWindowOrder.h"
#endif

#include <QGuiApplication>
#include <QPoint>
#include <QVariant>
#include <QWindow>

void WindowShower::showAsItWas( QWindow* window )
{
  if( window == nullptr )
    return;
  if( window->windowStates().testFlag( Qt::WindowMinimized ) )
    window->setWindowStates( window->windowStates() & ~Qt::WindowMinimized );
  window->setVisible( true );
}

bool WindowShower::isSupported()
{
  return !QGuiApplication::platformName().startsWith( QLatin1String( "wayland" ) );
}

void WindowShower::showWithoutFocus( QWindow* window )
{
  if( window == nullptr )
    return;

  qCDebug( lcUi ) << "WindowShower shows the window without the focus:" << ( !window->isVisible() ? "it was hidden" : window->windowStates().testFlag( Qt::WindowMinimized ) ? "it was minimized" : "it was behind" );
#if defined( Q_OS_WIN )
  if( QGuiApplication::platformName() == QLatin1String( "windows" ) )
  {
    bringUpOnWindows( *window );
    return;
  }
#endif
  const QVariant before = window->property( c_showWithoutActivating );
  window->setProperty( c_showWithoutActivating, true );
  const bool is_x11 = QGuiApplication::platformName() == QLatin1String( "xcb" );
  // X11's window managers give the keyboard to a window that raises itself or comes up from the taskbar; a window mapped anew
  // with the user's time at 0, as Qt does with the property, they put in front without it.
  const QPoint position = window->position();
  if( is_x11 && window->isVisible() )
    window->setVisible( false );
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  if( is_x11 && window->handle() )
    prepareForX11sMap( *window );
#endif
  if( window->windowStates().testFlag( Qt::WindowMinimized ) )
    window->setWindowStates( window->windowStates() & ~Qt::WindowMinimized );
  if( !window->isVisible() )
  {
    if( is_x11 && window->windowStates() == Qt::WindowNoState )
      window->setPosition( position );
    window->setVisible( true );
  }
#if defined( Q_OS_MACOS )
  MacWindowOrder::orderInFront( window ); // raise() would activate BeeBEEP
#else
  if( !is_x11 )
    window->raise();
#endif
  window->setProperty( c_showWithoutActivating, before ); // the next show, the person's own, takes the focus
}
