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
#include "MacWindowOrder.h"

#import <AppKit/AppKit.h>

#include <QGuiApplication>
#include <QWindow>

void MacWindowOrder::orderInFront( QWindow* window )
{
  if( window == nullptr || !window->isVisible() )
    return;
  if( QGuiApplication::platformName() != QLatin1String( "cocoa" ) )
  {
    window->raise(); // another platform's winId() is no NSView
    return;
  }
  NSWindow* ns_window = reinterpret_cast<NSView*>( window->winId() ).window;
  // One still coming up from the Dock is not in sight yet, and arrives in front by itself.
  if( ns_window.visible )
    [ns_window orderFrontRegardless];
}
