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

#ifndef NOMINMAX
#define NOMINMAX // windows.h's min/max macros would break any std::min after it
#endif
#include <windows.h>

#include <QVariant>
#include <QWindow>

// Documented at its declaration, which exists on this system only: the API reference leaves it out.
//! @cond
void WindowShower::bringUpOnWindows( QWindow& window )
{
  if( !window.isVisible() )
  {
    if( window.windowStates() & ( Qt::WindowMaximized | Qt::WindowMinimized ) )
    {
      // Qt's way not to activate has one size, the normal one: minimized first, which activates nothing either, and up from there.
      window.setWindowStates( window.windowStates() | Qt::WindowMinimized );
      window.setVisible( true );
    }
    else
    {
      const QVariant before = window.property( c_showWithoutActivating );
      window.setProperty( c_showWithoutActivating, true );
      window.setVisible( true );
      window.setProperty( c_showWithoutActivating, before ); // the next show, the person's own, takes the focus
    }
  }

  const auto handle = reinterpret_cast<HWND>( window.winId() );
  // Not through Qt, which activates what it takes out of the taskbar. Windows brings it back maximized if it was, and tells Qt.
  if( IsIconic( handle ) )
    ShowWindow( handle, SW_SHOWNOACTIVATE );

  // Above the program in use: Windows ignores a background program that asks for the top, but not one that asks to stay on top.
  constexpr UINT c_onlyTheOrder = SWP_NOACTIVATE | SWP_NOMOVE | SWP_NOSIZE;
  const bool stays_on_top = ( GetWindowLongPtrW( handle, GWL_EXSTYLE ) & WS_EX_TOPMOST ) != 0;
  SetWindowPos( handle, HWND_TOPMOST, 0, 0, 0, 0, c_onlyTheOrder );
  if( !stays_on_top )
    SetWindowPos( handle, HWND_NOTOPMOST, 0, 0, 0, 0, c_onlyTheOrder );
}
//! @endcond
