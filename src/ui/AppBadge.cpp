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

#include "AppBadge.h"

#include "MainThreadStage.h"

#include <QStringList>

#include <algorithm>
#include <utility>

AppBadge::AppBadge( NumberSink number_sink, TraySink tray_sink, QObject* parent )
  : QObject( parent )
  , m_numberSink( std::move( number_sink ) )
  , m_traySink( std::move( tray_sink ) )
{
  setObjectName( QStringLiteral( "AppBadge" ) );
}

void AppBadge::setUnreadCount( int count )
{
  count = std::max( 0, count );
  if( count == m_count )
    return;
  m_count = count;
  const MainThreadStage stage( "setting the app's badge" ); // the Dock's or the launcher's number, the tray's icon
  if( m_numberSink )
    m_numberSink( m_count );
  if( m_traySink )
    m_traySink( m_count, m_attention );
  emit toolTipLineChanged();
}

void AppBadge::setAttention( bool attention )
{
  if( attention == m_attention )
    return;
  m_attention = attention;
  const MainThreadStage stage( "setting the app's badge" );
  if( m_traySink )
    m_traySink( m_count, m_attention );
  emit toolTipLineChanged();
}

QString AppBadge::toolTipLine() const
{
  QStringList lines;
  if( m_count > 0 )
    lines.append( tr( "%n unread message(s)", "the tray icon's tooltip", m_count ) );
  if( m_attention )
    lines.append( tr( "A notice from BeeBEEP is waiting", "the tray icon's tooltip: a notice about BeeBEEP itself (another device uses the profile) was shown and is still open" ) );
  return lines.join( QLatin1Char( '\n' ) );
}
