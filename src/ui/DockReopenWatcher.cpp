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

#include "DockReopenWatcher.h"
#include "AppAction.h"
#include "Log.h"

#include <QGuiApplication>
#include <QWindow>

#include <algorithm>

DockReopenWatcher::DockReopenWatcher( AppAction* show, std::function<bool()> window_shown, Qt::ApplicationState initial_state, QObject* parent )
 : QObject( parent ),
   mp_show( show ),
   m_windowShown( std::move( window_shown ) ),
   m_previousState( initial_state )
{
  setObjectName( QStringLiteral( "DockReopenWatcher" ) );
  if( qGuiApp )
    connect( qGuiApp, &QGuiApplication::applicationStateChanged, this, &DockReopenWatcher::onApplicationStateChanged );
}

bool DockReopenWatcher::anyShown( const QWindowList& windows )
{
  return std::any_of( windows.cbegin(), windows.cend(), []( const QWindow* window ) { return window && window->isVisible(); } );
}

void DockReopenWatcher::onApplicationStateChanged( Qt::ApplicationState state )
{
  const bool is_reopen = state == Qt::ApplicationActive && m_previousState == Qt::ApplicationActive;
  m_previousState = state;
  if( !is_reopen || m_windowShown() )
    return;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "a click on the Dock icon with no window shown: showing the main window";
  mp_show->trigger();
}
