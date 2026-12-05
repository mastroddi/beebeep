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

#include "QuitAppleEventHandler.h"

#include "Log.h"

#include <QMetaObject>

#import <AppKit/AppKit.h>
#import <CoreServices/CoreServices.h>

namespace
{

/**
 * The event's kAEQuitReason, 0 when it has none. The header calls it a
 * parameter and Apple's own sample code reads it as an attribute: both are read.
 */
quint32 quitReason( const AppleEvent* event )
{
  OSType reason = 0;
  DescType actual_type = typeNull;
  Size actual_size = 0;
  if( AEGetAttributePtr( event, kAEQuitReason, typeType, &actual_type, &reason, sizeof( reason ), &actual_size ) == noErr && actual_size == sizeof( reason ) )
    return reason;
  if( AEGetParamPtr( event, kAEQuitReason, typeType, &actual_type, &reason, sizeof( reason ), &actual_size ) == noErr && actual_size == sizeof( reason ) )
    return reason;
  return 0;
}

QByteArray fourCharCode( quint32 code )
{
  QByteArray text( 4, '?' );
  for( int i = 0; i < 4; ++i )
  {
    const char c = static_cast<char>( ( code >> ( 8 * ( 3 - i ) ) ) & 0xFF );
    if( c >= 0x20 && c < 0x7F )
      text[ i ] = c;
  }
  return text;
}

OSErr handleQuitEvent( const AppleEvent* event, AppleEvent*, SRefCon refcon )
{
  static_cast<QuitAppleEventHandler*>( refcon )->takeQuit( quitReason( event ) );
  return noErr;
}

} // anonymous namespace

QuitAppleEventHandler::QuitAppleEventHandler( std::function<void()> persons_quit, QObject* parent )
 : QObject( parent ),
   m_personsQuit( std::move( persons_quit ) )
{
  setObjectName( QStringLiteral( "QuitAppleEventHandler" ) );
  if( !m_personsQuit )
    m_personsQuit = []() { [NSApp terminate:nil]; };
  if( NSApp == nil )
    return; // no AppKit application: no quit event to answer
  if( [NSRunningApplication currentApplication].finishedLaunching )
  {
    install();
    return;
  }
  id observer = [[NSNotificationCenter defaultCenter] addObserverForName:NSApplicationDidFinishLaunchingNotification object:nil
                                                                   queue:[NSOperationQueue mainQueue] usingBlock:^( NSNotification* ) { install(); }];
  mp_launchObserver = [observer retain];
}

QuitAppleEventHandler::~QuitAppleEventHandler()
{
  if( mp_launchObserver )
  {
    [[NSNotificationCenter defaultCenter] removeObserver:static_cast<id>( mp_launchObserver )];
    [static_cast<id>( mp_launchObserver ) release];
  }
  if( mp_handler )
  {
    const AEEventHandlerUPP handler = reinterpret_cast<AEEventHandlerUPP>( mp_handler );
    AERemoveEventHandler( kCoreEventClass, kAEQuitApplication, handler, false );
    DisposeAEEventHandlerUPP( handler );
  }
}

void QuitAppleEventHandler::install()
{
  if( mp_launchObserver )
  {
    [[NSNotificationCenter defaultCenter] removeObserver:static_cast<id>( mp_launchObserver )];
    [static_cast<id>( mp_launchObserver ) release];
    mp_launchObserver = nullptr;
  }
  if( mp_handler )
    return;
  const AEEventHandlerUPP handler = NewAEEventHandlerUPP( handleQuitEvent );
  const OSErr installed = AEInstallEventHandler( kCoreEventClass, kAEQuitApplication, handler, reinterpret_cast<SRefCon>( this ), false );
  if( installed != noErr )
  {
    DisposeAEEventHandlerUPP( handler );
    qCWarning( lcApp ) << qPrintable( objectName() ) << "cannot install the quit Apple Event handler:" << installed
                       << "-- a logout will reach BeeBEEP as a quit the person asked for";
    return;
  }
  mp_handler = reinterpret_cast<void*>( handler );
  qCDebug( lcApp ) << qPrintable( objectName() ) << "installed: a logout, a restart or a shutdown is the system's quit";
}

void QuitAppleEventHandler::takeQuit( quint32 reason )
{
  if( reason == 0 )
  {
    qCDebug( lcApp ) << qPrintable( objectName() ) << "quit Apple Event with no reason -- the person's quit";
    m_personsQuit();
    return;
  }
  qCInfo( lcApp ) << qPrintable( objectName() )
                  << qPrintable( QStringLiteral( "BeeBEEP quit by the system ('%1') -- the session's end" ).arg( QLatin1String( fourCharCode( reason ) ) ) );
  QMetaObject::invokeMethod( this, [ this ]() { emit systemQuitAsked(); }, Qt::QueuedConnection );
}
