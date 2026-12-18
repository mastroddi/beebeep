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

#include "NewMessagesBarController.h"

#include "CoreClient.h"
#include "Log.h"
#include "NotificationController.h"
#include "SystemQuietProbe.h"
#include "TrayCornerPlace.h"

#include <QGuiApplication>
#include <QScreen>
#include <QWindow>

#include <utility>

namespace
{
  constexpr int c_quietRecheckMsecs = 3000; // a program leaving full screen: the bar is back soon after
}

NewMessagesBarController::NewMessagesBarController( CoreClient& client, NotificationController& notifications, bool supported, QObject* parent )
 : QObject( parent ),
   m_client( client ),
   m_notifications( notifications ),
   m_supported( supported )
{
  setObjectName( QStringLiteral( "NewMessagesBarController" ) );
  m_quietTimer.setInterval( c_quietRecheckMsecs );
  connect( &m_quietTimer, &QTimer::timeout, this, &NewMessagesBarController::update );

  connect( &m_client, &CoreClient::newMessagesBarEnabledChanged, this, [ this ]()
  {
    emit enabledChanged();
    update();
  } );
  connect( &m_client, &CoreClient::windowShownOnMessageChanged, this, &NewMessagesBarController::update );
  connect( &m_notifications, &NotificationController::windowActiveChanged, this, [ this ]()
  {
    if( m_notifications.isWindowActive() && std::exchange( m_opened, false ) )
      m_dismissed = false; // the click did its work: what is still unread when BeeBEEP is left has its bar again
    update();
  } );
  connect( &m_notifications, &NotificationController::messageNoticed, this, [ this ]() { m_dismissed = m_opened = false; } );
  connect( &m_notifications, &NotificationController::noticedCountChanged, this, [ this ]()
  {
    emit countChanged();
    update();
  } );

  const auto follow = [ this ]( QScreen* p_screen ) { connect( p_screen, &QScreen::availableGeometryChanged, this, &NewMessagesBarController::placeOutdated ); };
  for( QScreen* p_screen : QGuiApplication::screens() )
    follow( p_screen );
  connect( qGuiApp, &QGuiApplication::screenAdded, this, [ this, follow ]( QScreen* p_screen )
  {
    follow( p_screen );
    emit placeOutdated();
  } );
  connect( qGuiApp, &QGuiApplication::screenRemoved, this, &NewMessagesBarController::placeOutdated, Qt::QueuedConnection ); // once it is out of the list
  connect( qGuiApp, &QGuiApplication::primaryScreenChanged, this, &NewMessagesBarController::placeOutdated );
}

bool NewMessagesBarController::isEnabled() const noexcept
{
  return m_client.state().settings().newMessagesBarEnabled();
}

void NewMessagesBarController::setEnabled( bool enabled )
{
  m_client.setNewMessagesBarEnabled( enabled ); // enabledChanged() follows Core's own signal, only on a real change
}

int NewMessagesBarController::count() const noexcept
{
  return m_notifications.noticedCount();
}

void NewMessagesBarController::setTrayGeometry( std::function<QRect()> tray_geometry )
{
  m_trayGeometry = std::move( tray_geometry );
}

void NewMessagesBarController::setQuietProbe( SystemQuietProbe* p_quiet_probe )
{
  mp_quietProbe = p_quiet_probe;
  update();
}

void NewMessagesBarController::setFullScreenProbe( std::function<bool()> is_full_screen_in_front )
{
  m_isFullScreenInFront = std::move( is_full_screen_in_front );
  update();
}

void NewMessagesBarController::setSessionActive( bool active )
{
  m_sessionActive = active;
  update();
}

void NewMessagesBarController::setRingWindowShown( bool shown )
{
  m_ringWindowShown = shown;
  update();
}

void NewMessagesBarController::setQuietRecheckMsecs( int msecs )
{
  m_quietTimer.setInterval( msecs );
}

void NewMessagesBarController::open()
{
  m_opened = true;
  dismiss(); // also where the system refuses to bring BeeBEEP forward
  m_notifications.openNewestNoticed();
}

void NewMessagesBarController::dismiss()
{
  m_dismissed = true;
  update();
}

void NewMessagesBarController::place( QWindow* p_bar )
{
  if( p_bar == nullptr )
    return;
#if defined( Q_OS_MACOS )
  // Qt's own switch, private: macOS hides a tool window while another application is active, and this one is
  // shown exactly then.
  p_bar->setProperty( "_q_macAlwaysShowToolWindow", true );
#endif
  const QRect tray = m_trayGeometry ? m_trayGeometry() : QRect();
  QScreen* p_screen = tray.isEmpty() ? nullptr : QGuiApplication::screenAt( tray.center() );
  if( p_screen == nullptr )
    p_screen = QGuiApplication::primaryScreen();
  if( p_screen == nullptr )
    return;
  p_bar->setScreen( p_screen );
  p_bar->setPosition( TrayCornerPlace::positionOf( { p_screen->geometry(), p_screen->availableGeometry() }, tray, p_bar->size(), QGuiApplication::isRightToLeft() ) );
}

bool NewMessagesBarController::isDue()
{
  if( !m_supported || !m_sessionActive || !isEnabled() || m_dismissed || count() == 0 || m_client.state().settings().windowShownOnMessage() )
  {
    m_quietTimer.stop();
    return false;
  }
  if( ( mp_quietProbe != nullptr || m_isFullScreenInFront ) && !m_quietTimer.isActive() )
    m_quietTimer.start();
  return !m_ringWindowShown && !m_notifications.isWindowInFront() && ( mp_quietProbe == nullptr || !mp_quietProbe->isQuiet() )
         && !( m_isFullScreenInFront && m_isFullScreenInFront() );
}

void NewMessagesBarController::update()
{
  const bool shown = isDue();
  if( m_shown == shown )
    return;
  m_shown = shown;
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( shown ? "shows the bar:" : "puts the bar away:" ) << count() << "new message(s)";
  emit shownChanged();
}
