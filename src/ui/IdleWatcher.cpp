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

#include "IdleWatcher.h"
#include "InputIdleProbe.h"
#include "Log.h"

#include <algorithm>

namespace
{
constexpr qint64 c_msecsPerMinute = 60 * 1000;
}

IdleWatcher::IdleWatcher( InputIdleProbe& probe, QObject* parent )
 : QObject( parent ),
   m_probe( probe )
{
  setObjectName( QStringLiteral( "IdleWatcher" ) );
  connect( &m_probe, &InputIdleProbe::idleChanged, this, &IdleWatcher::decide );
}

bool IdleWatcher::isIdle() const noexcept
{
  return m_idle;
}

void IdleWatcher::setAwayAfterMinutes( int minutes )
{
  minutes = std::max( minutes, 0 );
  if( minutes == m_awayAfterMinutes )
    return;
  m_awayAfterMinutes = minutes;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "idle after" << minutes << "minutes without input" << ( minutes == 0 ? "(never)" : "" );
  m_probe.watch( minutes * c_msecsPerMinute );
  decide();
}

void IdleWatcher::setSessionActive( bool active )
{
  if( active == m_sessionActive )
    return;
  m_sessionActive = active;
  if( active )
    m_probe.noteInput(); // back at the screen: the wait starts again from now
  decide();
}

void IdleWatcher::setApplicationActive( bool active )
{
  if( active )
    m_probe.noteInput();
}

void IdleWatcher::decide()
{
  const bool idle = m_awayAfterMinutes > 0 && ( m_probe.isIdle() || !m_sessionActive );
  if( idle == m_idle )
    return;
  m_idle = idle;
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( idle ? "this computer is left alone" : "this computer is in use" )
                  << ( m_sessionActive ? "" : "(the session is away from the screen)" );
  emit idleChanged( idle );
}
