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


#include "SessionScreenPlacement.h"

#include <QtEnvironmentVariables>

SessionScreenPlacement::Placement SessionScreenPlacement::place( bool phone, bool is_bundle, bool web_view_in_use, bool own_window_asked ) noexcept
{
  if( is_bundle )
  {
    if( !web_view_in_use )
      return Placement::Stack; // the page is in the browser's window: the screen says so, beside the chat
    return phone ? Placement::Host : Placement::Window;
  }
  return own_window_asked ? Placement::Window : Placement::Stack;
}

QString SessionScreenPlacement::placementName( Placement placement )
{
  switch( placement )
  {
  case Placement::Window:
    return QStringLiteral( "window" );
  case Placement::Host:
    return QStringLiteral( "host" );
  case Placement::Stack:
    break;
  }
  return QStringLiteral( "stack" );
}

bool SessionScreenPlacement::isPhone()
{
#if defined( Q_OS_ANDROID ) || defined( Q_OS_IOS )
  return true;
#elif !defined( QT_NO_DEBUG )
  return qEnvironmentVariableIsSet( "BEEBEEP_DEBUG_PHONE_SESSION_SCREENS" );
#else
  return false;
#endif
}
