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

#include "ApplicationStateWatcher.h"

#include <QGuiApplication>

#include <utility>

ApplicationStateWatcher::ApplicationStateWatcher( QObject* parent )
  : ApplicationStateWatcher( &QGuiApplication::applicationState, parent )
{
}

ApplicationStateWatcher::ApplicationStateWatcher( std::function<Qt::ApplicationState()> read_state, QObject* parent )
  : QObject( parent )
  , m_readState( std::move( read_state ) )
  , m_state( m_readState() )
{
  setObjectName( "ApplicationStateWatcher" );
  connect( qGuiApp, &QGuiApplication::applicationStateChanged, this, &ApplicationStateWatcher::onSomethingChanged );
}

Qt::ApplicationState ApplicationStateWatcher::state() const noexcept
{
  return m_state;
}

void ApplicationStateWatcher::onSomethingChanged()
{
  const Qt::ApplicationState now = m_readState();
  if( now == m_state )
    return;

  m_state = now;
  emit stateChanged( now );
}
