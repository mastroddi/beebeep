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

#include "TrayMenu.h"
#include "AppAction.h"
#include "NotificationController.h"

#include <QAction>
#include <QGuiApplication>
#include <QIcon>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QSvgRenderer>

namespace
{

constexpr int c_iconPixels = 32;

/** One of our icons (black on transparent) drawn in color. */
[[nodiscard]] QIcon tintedIcon( const QString& name, const QColor& color )
{
  QPixmap pixmap( c_iconPixels, c_iconPixels );
  pixmap.fill( Qt::transparent );
  QPainter painter( &pixmap );
  painter.setRenderHint( QPainter::Antialiasing );
  QSvgRenderer( QStringLiteral( ":/icons/%1.svg" ).arg( name ) ).render( &painter );
  painter.setCompositionMode( QPainter::CompositionMode_SourceIn );
  painter.fillRect( pixmap.rect(), color );
  painter.end();
  return QIcon( pixmap );
}

[[nodiscard]] QAction* separator( QObject* parent )
{
  auto* action = new QAction( parent );
  action->setSeparator( true );
  return action;
}

} // anonymous namespace

TrayMenu::TrayMenu( AppAction& show_action, AppAction& quit_action, NotificationController& notifications, QObject* parent )
 : QObject( parent ),
   m_notifications( notifications )
{
  setObjectName( QStringLiteral( "TrayMenu" ) );
  const QColor ink = QGuiApplication::palette().color( QPalette::WindowText );
  m_bellIcon = tintedIcon( QStringLiteral( "bell" ), ink );
  m_bellOffIcon = tintedIcon( QStringLiteral( "bell-off" ), ink );

  mp_showAction = new QAction( tintedIcon( QStringLiteral( "app-window" ), ink ), show_action.text(), this );
  connect( mp_showAction, &QAction::triggered, &show_action, &AppAction::trigger );

  // A click does what the item says: the opposite of the setting now, read at the click.
  mp_notificationsAction = new QAction( this );
  connect( mp_notificationsAction, &QAction::triggered, this, [ this ]()
  {
    m_notifications.setNotificationsEnabled( !m_notifications.notificationsEnabled() );
  } );
  connect( &notifications, &NotificationController::notificationsEnabledChanged, this, [ this ]()
  {
    showNotificationsState( m_notifications.notificationsEnabled() );
  } );
  showNotificationsState( notifications.notificationsEnabled() );

  mp_quitAction = new QAction( QIcon::fromTheme( QStringLiteral( "application-exit" ), tintedIcon( QStringLiteral( "close" ), ink ) ), quit_action.text(), this );
  connect( mp_quitAction, &QAction::triggered, &quit_action, &AppAction::trigger );

  m_actions = { mp_showAction, separator( this ), mp_notificationsAction, separator( this ), mp_quitAction };
}

void TrayMenu::showNotificationsState( bool enabled )
{
  if( enabled )
  {
    //: The tray icon's menu while notifications are on: what a click on it does.
    mp_notificationsAction->setText( tr( "Turn off notifications" ) );
    mp_notificationsAction->setIcon( m_bellOffIcon );
  }
  else
  {
    //: The tray icon's menu while notifications are off: what a click on it does.
    mp_notificationsAction->setText( tr( "Turn on notifications" ) );
    mp_notificationsAction->setIcon( m_bellIcon );
  }
}

QList<QAction*> TrayMenu::actions() const
{
  return m_actions;
}

QAction* TrayMenu::notificationsAction() const noexcept
{
  return mp_notificationsAction;
}
