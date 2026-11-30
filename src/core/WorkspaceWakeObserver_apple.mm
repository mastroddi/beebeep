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

#include "WorkspaceWakeObserver.h"

#import <AppKit/AppKit.h>

WorkspaceWakeObserver::WorkspaceWakeObserver( QObject* parent )
  : QObject( parent )
{
  setObjectName( QStringLiteral( "WorkspaceWakeObserver" ) );
  NSNotificationCenter* center = [[NSWorkspace sharedWorkspace] notificationCenter];
  id did_wake = [center addObserverForName:NSWorkspaceDidWakeNotification object:nil queue:[NSOperationQueue mainQueue]
                                usingBlock:^( NSNotification* ) { emit woke( QStringLiteral( "NSWorkspaceDidWakeNotification" ) ); }];
  id screens_did_wake = [center addObserverForName:NSWorkspaceScreensDidWakeNotification object:nil queue:[NSOperationQueue mainQueue]
                                        usingBlock:^( NSNotification* ) { emit woke( QStringLiteral( "NSWorkspaceScreensDidWakeNotification" ) ); }];
  mp_didWakeToken = [did_wake retain];
  mp_screensDidWakeToken = [screens_did_wake retain];
}

WorkspaceWakeObserver::~WorkspaceWakeObserver()
{
  NSNotificationCenter* center = [[NSWorkspace sharedWorkspace] notificationCenter];
  for( void* token : { mp_didWakeToken, mp_screensDidWakeToken } )
  {
    if( !token )
      continue;
    [center removeObserver:static_cast<id>( token )];
    [static_cast<id>( token ) release];
  }
}
