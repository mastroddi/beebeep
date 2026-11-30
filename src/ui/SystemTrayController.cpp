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

#include "SystemTrayController.h"
#include "Log.h"
#if defined( Q_OS_WIN )
#include "SilentTrayBalloon.h"
#endif

#include <QCursor>
#include <QIcon>
#include <QSettings>

#if !defined( Q_OS_MACOS ) // a Mac has no choice to keep
namespace
{

// Same free-standing-key pattern as Log::isPanicModeEnabled()/
// setPanicModeEnabled() -- no dedicated Settings class exists yet for
// this to live in instead (see this class's own header comment).
constexpr auto c_minimizeToTraySettingsKey = "SystemTray/MinimizeToTray";
// The close button puts the window away unless the person, or an rc, said otherwise.
constexpr bool c_minimizeToTrayByDefault = true;

} // anonymous namespace
#endif

SystemTrayController::SystemTrayController( QSettings& settings, AppAction& show_action, AppAction& quit_action, NotificationController& notifications,
                                          TrayClickTarget::Mode balloons, QObject* parent )
 : DesktopNotifier( parent ),
   m_settings( settings ),
   m_showAction( show_action ),
   m_menuActions( show_action, quit_action, notifications ),
   m_clickTarget( balloons )
{
  setObjectName( QStringLiteral( "SystemTrayController" ) );

  m_trayIcon.setIcon( QIcon( QStringLiteral( ":/icons/beebeep-flat.svg" ) ) ); // the flat bee
  m_trayIcon.setToolTip( QStringLiteral( "BeeBEEP" ) );

  m_menu.addActions( m_menuActions.actions() );
  m_trayIcon.setContextMenu( &m_menu );

  connect( &m_trayIcon, &QSystemTrayIcon::activated, this, &SystemTrayController::onActivated );
  connect( &m_trayIcon, &QSystemTrayIcon::messageClicked, this, [ this ]()
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "balloon clicked:" << ( m_clickTarget.chatId() == ID_INVALID ? "the chat list" : "its chat" );
    emit clicked( m_clickTarget.chatId(), m_clickTarget.messageUuid() );
  } );

  // Present for the whole life of the process, not just while minimized
  // -- see this class's own header comment on why the icon and the
  // notification host are the same object.
  m_trayIcon.show();
}

void SystemTrayController::show( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid )
{
  m_clickTarget.shown( chat_id, message_uuid );
#if defined( Q_OS_WIN )
  m_lastBalloonSounds = !SilentTrayBalloon::show( title, text );
  if( !m_lastBalloonSounds )
    return;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "cannot reach Qt's tray icon: the balloon goes through Qt, with Windows' sound";
#endif
  m_trayIcon.showMessage( title, text, QSystemTrayIcon::Information );
}

bool SystemTrayController::playsItsOwnSound() const noexcept
{
  return m_lastBalloonSounds;
}

bool SystemTrayController::isMinimizeToTrayEnabled() const
{
#if defined( Q_OS_MACOS )
  return true; // the Mac's rule: closing the window never quits, whatever an rc carries
#else
  return m_settings.value( QLatin1String( c_minimizeToTraySettingsKey ), c_minimizeToTrayByDefault ).toBool();
#endif
}

void SystemTrayController::setToolTipLine( const QString& line )
{
  m_trayIcon.setToolTip( line.isEmpty() ? QStringLiteral( "BeeBEEP" ) : QStringLiteral( "BeeBEEP\n%1" ).arg( line ) );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "tooltip:" << m_trayIcon.toolTip();
}

void SystemTrayController::setMinimizeToTrayEnabled( bool enabled )
{
#if defined( Q_OS_MACOS )
  Q_UNUSED( enabled ) // no choice on a Mac: nothing to keep
#else
  if( isMinimizeToTrayEnabled() == enabled )
    return;

  m_settings.setValue( QLatin1String( c_minimizeToTraySettingsKey ), enabled );
  emit minimizeToTrayEnabledChanged();
#endif
}

void SystemTrayController::onActivated( QSystemTrayIcon::ActivationReason reason )
{
  // Context (right-click) is Qt's own, once setContextMenu() was called:
  // only the left-click is this class's, and it always shows the window.
  if( reason == QSystemTrayIcon::Trigger )
    m_showAction.trigger();
}
