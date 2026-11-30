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

#include "TickManager.h"

TickManager::TickManager( int interval_msecs, QObject* parent )
  : QObject( parent )
{
  setObjectName( "TickManager" );

  m_timer.setInterval( interval_msecs );
  connect( &m_timer, &QTimer::timeout, this, &TickManager::tickEvent );
}

void TickManager::startTicks()
{
  if( m_timer.isActive() )
    return;

  m_timer.start();
}

void TickManager::stopTicks()
{
  m_timer.stop();
}
