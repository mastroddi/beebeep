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
#include "SystemBanner.h"
#include "Log.h"

SystemBanner::SystemBanner( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "SystemBanner" ) );
  m_timer.setSingleShot( true );
  connect( &m_timer, &QTimer::timeout, this, &SystemBanner::hide );
  // The person dealt with it: gone before whoever listens acts on it.
  connect( this, &SystemBanner::tapped, this, &SystemBanner::hide );
  connect( this, &SystemBanner::actionTriggered, this, &SystemBanner::hide );
}

void SystemBanner::show( const QString& text, const QString& action_text, int msecs, const QColor& background, const QColor& ink )
{
  if( !isAvailable() || text.isEmpty() )
    return;
  //: The cross of a notice at the top of the screen, for a screen reader: the verb.
  draw( text, action_text, tr( "Close" ), background, ink );
  m_timer.start( msecs );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "shows a notice for" << msecs << "ms";
  if( m_shown )
    return;
  m_shown = true;
  emit shownChanged();
}

void SystemBanner::hide()
{
  if( !m_shown )
    return;
  m_timer.stop();
  erase();
  m_shown = false;
  emit shownChanged();
}

void SystemBanner::draw( const QString&, const QString&, const QString&, const QColor&, const QColor& )
{
}

void SystemBanner::erase()
{
}
