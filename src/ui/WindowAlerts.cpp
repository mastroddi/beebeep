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

#include "WindowAlerts.h"

#include <QMetaObject>

#include <iterator>

void WindowAlerts::note( QWindow* window, VNumber chat_id )
{
  for( Alert& alert : m_alerts )
  {
    if( alert.isMain == ( window == nullptr ) && alert.window == window )
    {
      alert.chats.insert( chat_id );
      return;
    }
  }
  m_alerts.append( Alert{ .isMain = window == nullptr, .window = window, .chats = { chat_id } } );
}

void WindowAlerts::seen( QWindow* window )
{
  m_alerts.removeIf( [ window ]( const Alert& alert ) { return alert.isMain == ( window == nullptr ) && alert.window == window; } );
}

QList<QWindow*> WindowAlerts::read( VNumber chat_id )
{
  QList<QWindow*> ended;
  for( auto it = m_alerts.begin(); it != m_alerts.end(); )
  {
    const bool is_gone = !it->isMain && !it->window; // closed meanwhile, its alert with it
    const bool is_ended = !is_gone && it->chats.remove( chat_id ) && it->chats.isEmpty();
    if( is_ended )
      ended.append( it->window.data() );
    it = is_gone || is_ended ? m_alerts.erase( it ) : std::next( it );
  }
  return ended;
}

bool WindowAlerts::end( QWindow* window )
{
  return window != nullptr && QMetaObject::invokeMethod( window, "_q_clearAlert", Qt::DirectConnection );
}
