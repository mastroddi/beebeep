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

#include "ChatWindowLayout.h"
#include "ChatWindowsSetting.h"
#include "Log.h"
#include "WindowGeometryController.h"

#include <QTimer>
#include <QWindow>

namespace
{
constexpr auto c_group = "ChatWindowPlaces"; // settings-key-group: ChatWindowPlaces
constexpr auto c_timerName = "chatPlaceTimer";
} // anonymous namespace

ChatWindowLayout::ChatWindowLayout( WindowGeometryController& geometry, ChatWindowsSetting& setting, QObject* parent )
 : QObject( parent ),
   m_geometry( geometry ),
   m_setting( setting )
{
  setObjectName( QStringLiteral( "ChatWindowLayout" ) );
  connect( &m_setting, &ChatWindowsSetting::restoresLayoutChanged, this, [ this ]()
  {
    if( !m_setting.restoresLayout() )
      forgetAll();
  } );
  connect( &m_setting, &ChatWindowsSetting::everyChatChanged, this, [ this ]()
  {
    if( !m_setting.isEveryChat() )
      forgetAll(); // the windows still open write theirs again (follow())
  } );
}

QString ChatWindowLayout::groupOf( VNumber chat_id )
{
  return QStringLiteral( "%1/%2" ).arg( QLatin1String( c_group ) ).arg( chat_id );
}

bool ChatWindowLayout::isRemembered( VNumber chat_id ) const
{
  return chat_id != ID_INVALID && m_setting.restoresLayout() && m_geometry.hasSavedGeometry( groupOf( chat_id ) );
}

bool ChatWindowLayout::restore( QWindow& window, VNumber chat_id )
{
  if( !isRemembered( chat_id ) )
    return false;
  const QString group = groupOf( chat_id );
  const bool placed = m_geometry.restoreWindowGeometry( &window, group );
  m_geometry.restoreMaximized( &window, group );
  return placed;
}

void ChatWindowLayout::follow( QWindow& window, VNumber chat_id )
{
  auto* settled = new QTimer( &window );
  settled->setObjectName( QLatin1String( c_timerName ) );
  settled->setSingleShot( true );
  settled->setInterval( c_saveDelayMsecs );
  connect( settled, &QTimer::timeout, this, [ this, &window, chat_id ]() { save( window, chat_id ); } );
  const auto moved = [ settled ]() { settled->start(); };
  connect( &window, &QWindow::xChanged, settled, moved );
  connect( &window, &QWindow::yChanged, settled, moved );
  connect( &window, &QWindow::widthChanged, settled, moved );
  connect( &window, &QWindow::heightChanged, settled, moved );
  connect( &window, &QWindow::visibilityChanged, settled, moved );
  connect( &m_setting, &ChatWindowsSetting::restoresLayoutChanged, settled, moved );
  connect( &m_setting, &ChatWindowsSetting::everyChatChanged, settled, moved );
  save( window, chat_id );
}

void ChatWindowLayout::unfollow( QWindow& window )
{
  delete window.findChild<QTimer*>( QLatin1String( c_timerName ), Qt::FindDirectChildrenOnly );
}

void ChatWindowLayout::save( QWindow& window, VNumber chat_id )
{
  if( m_setting.restoresLayout() )
    m_geometry.saveWindowGeometry( &window, groupOf( chat_id ) );
}

void ChatWindowLayout::forget( VNumber chat_id )
{
  m_geometry.forgetGroup( groupOf( chat_id ) );
}

void ChatWindowLayout::forgetAll()
{
  m_geometry.forgetGroup( QLatin1String( c_group ) );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "forgot which chats were detached";
}
