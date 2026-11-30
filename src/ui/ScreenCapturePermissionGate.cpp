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

#include "ScreenCapturePermissionGate.h"
#include "Log.h"

#if defined( Q_OS_MACOS )
#include <CoreGraphics/CoreGraphics.h>
#endif

ScreenCapturePermissionGate::ScreenCapturePermissionGate( QObject* parent )
 : QObject( parent ),
#if defined( Q_OS_MACOS )
   m_granted( []() { return CGPreflightScreenCaptureAccess(); } ),
   m_request( []() { return CGRequestScreenCaptureAccess(); } )
#else
   m_granted( []() { return true; } ),
   m_request( []() { return true; } )
#endif
{
  setObjectName( QStringLiteral( "ScreenCapturePermissionGate" ) );
}

void ScreenCapturePermissionGate::setSystem( GrantedFunction granted, RequestFunction request )
{
  m_granted = std::move( granted );
  m_request = std::move( request );
}

bool ScreenCapturePermissionGate::allowed()
{
  if( m_granted() )
    return true;
  if( m_request() )
    return true;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the system does not allow the screen to be captured -- nothing starts";
  emit denied( deniedText() );
  return false;
}

QString ScreenCapturePermissionGate::deniedText()
{
#if defined( Q_OS_MACOS )
  //: The operating system's own words: use what that system shows in this language.
  return tr( "BeeBEEP may not record the screen: allow it in System Settings, Privacy & Security, Screen & System Audio Recording, then open BeeBEEP again" );
#else
  return tr( "BeeBEEP may not capture the screen: allow it in the system's settings" );
#endif
}
