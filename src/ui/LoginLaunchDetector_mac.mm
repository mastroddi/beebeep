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

#include "LoginLaunchDetector.h"

#include "Log.h"

#import <AppKit/AppKit.h>
#import <CoreServices/CoreServices.h>

LoginLaunchDetector::LoginLaunchDetector( Launch launch, QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "LoginLaunchDetector" ) );
  if( launch == Launch::Driven )
    return;
  if( NSApp == nil || [NSRunningApplication currentApplication].finishedLaunching )
  {
    m_known = true; // no launch to read: not the login item's
    return;
  }
  id did_finish = [[NSNotificationCenter defaultCenter] addObserverForName:NSApplicationDidFinishLaunchingNotification object:nil queue:nil
                                                                usingBlock:^( NSNotification* ) {
    NSAppleEventDescriptor* event = [[NSAppleEventManager sharedAppleEventManager] currentAppleEvent];
    finishLaunching( launchKind( event ? event.aeDesc : nullptr ) );
  }];
  mp_didFinishObserver = [did_finish retain];
}

LoginLaunchDetector::~LoginLaunchDetector()
{
  if( !mp_didFinishObserver )
    return;
  [[NSNotificationCenter defaultCenter] removeObserver:static_cast<id>( mp_didFinishObserver )];
  [static_cast<id>( mp_didFinishObserver ) release];
}

quint32 LoginLaunchDetector::launchKind( const void* apple_event )
{
  const AppleEvent* event = static_cast<const AppleEvent*>( apple_event );
  if( !event )
    return 0;
  OSType event_class = 0;
  OSType event_id = 0;
  DescType actual_type = typeNull;
  Size actual_size = 0;
  if( AEGetAttributePtr( event, keyEventClassAttr, typeType, &actual_type, &event_class, sizeof( event_class ), &actual_size ) != noErr
      || AEGetAttributePtr( event, keyEventIDAttr, typeType, &actual_type, &event_id, sizeof( event_id ), &actual_size ) != noErr
      || event_class != kCoreEventClass || event_id != kAEOpenApplication )
    return 0;
  OSType kind = 0;
  if( AEGetParamPtr( event, keyAEPropData, typeWildCard, &actual_type, &kind, sizeof( kind ), &actual_size ) == noErr && actual_size == sizeof( kind ) )
    return kind;
  return 0;
}

void LoginLaunchDetector::finishLaunching( quint32 launch_kind )
{
  if( m_known )
    return;
  m_known = true;
  m_startedAtLogin = launch_kind == keyAELaunchedAsLogInItem;
  if( m_startedAtLogin )
    qCDebug( lcUi ) << qPrintable( objectName() ) << "started at login: the open event says the login item launched it";
  emit known( m_startedAtLogin );
}
