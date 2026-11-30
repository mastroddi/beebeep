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

#include "SmartBackgroundHeartbeat.h"
#include "Log.h"

SmartBackgroundHeartbeat::SmartBackgroundHeartbeat( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "SmartBackgroundHeartbeat" ) );
}

void SmartBackgroundHeartbeat::setInFront( bool in_front )
{
  m_inFront = in_front;
  reconsider();
}

void SmartBackgroundHeartbeat::setKeptAlive( bool kept_alive )
{
  m_keptAlive = kept_alive;
  reconsider();
}

bool SmartBackgroundHeartbeat::isRunning() const noexcept
{
  return m_running;
}

void SmartBackgroundHeartbeat::reconsider()
{
  const bool running = m_inFront || m_keptAlive;
  if( running == m_running )
    return;
  m_running = running;
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( m_running ? "runs the heartbeat" : "pauses the heartbeat" ) << "-- in front:" << m_inFront << "kept alive:" << m_keptAlive;
  emit runningChanged( m_running );
}
