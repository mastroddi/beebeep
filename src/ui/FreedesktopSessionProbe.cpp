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

#include "FreedesktopSessionProbe.h"
#include "Log.h"

#include <QDBusMessage>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

namespace
{
const QString c_logindService = QStringLiteral( "org.freedesktop.login1" );
const QString c_logindPath = QStringLiteral( "/org/freedesktop/login1" );
const QString c_logindManagerInterface = QStringLiteral( "org.freedesktop.login1.Manager" );
const QString c_logindSessionInterface = QStringLiteral( "org.freedesktop.login1.Session" );
const QString c_propertiesInterface = QStringLiteral( "org.freedesktop.DBus.Properties" );
const QString c_activeProperty = QStringLiteral( "Active" );
const QString c_lockedHintProperty = QStringLiteral( "LockedHint" );
const QString c_displayProperty = QStringLiteral( "Display" );
const QString c_typeProperty = QStringLiteral( "Type" );

const QString c_screenSaverInterface = QStringLiteral( "org.freedesktop.ScreenSaver" );
const QStringList c_screenSaverPaths{ QStringLiteral( "/org/freedesktop/ScreenSaver" ), QStringLiteral( "/ScreenSaver" ) };

/** @brief How long a `Lock` with nothing else confirming it holds the session inactive. */
constexpr int c_lockConfirmMsecs = 5000;

/**
 * @brief The longest wait for logind's first answer before the probe counts as settled on what it has: a bus that never
 * answers must not keep the first window away for good.
 */
constexpr int c_firstReadMsecs = 2000;

/** @brief An X display without its screen number: ":0.0" and ":0" are one display. */
QString withoutScreen( const QString& x_display )
{
  const qsizetype colon = x_display.lastIndexOf( QLatin1Char( ':' ) );
  const qsizetype dot = x_display.indexOf( QLatin1Char( '.' ), colon + 1 );
  return colon < 0 || dot < 0 ? x_display : x_display.left( dot );
}
}

FreedesktopSessionProbe::FreedesktopSessionProbe( const QDBusConnection& system_bus, const QDBusConnection& session_bus, const QString& platform_name, const QString& x_display,
                                                  QObject* parent )
 : SessionActivityProbe( parent ),
   m_systemBus( system_bus ),
   m_sessionBus( session_bus ),
   m_platformName( platform_name ),
   m_xDisplay( x_display ),
   m_drawsOnASession( platform_name == QLatin1String( "xcb" ) || platform_name.startsWith( QLatin1String( "wayland" ) ) )
{
  setObjectName( QStringLiteral( "FreedesktopSessionProbe" ) );
  m_lockConfirmTimer.setSingleShot( true );
  m_lockConfirmTimer.setInterval( c_lockConfirmMsecs );
  connect( &m_lockConfirmTimer, &QTimer::timeout, this, &FreedesktopSessionProbe::onLockUnconfirmed );

  if( !m_drawsOnASession )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "draws on the" << m_platformName << "platform: no session's state to follow";
    return;
  }

  // Whoever owns the name: the screen saver's service is not always the one that says it.
  if( m_sessionBus.isConnected() )
  {
    for( const QString& path : c_screenSaverPaths )
      m_sessionBus.connect( QString(), path, c_screenSaverInterface, QStringLiteral( "ActiveChanged" ), this, SLOT( onScreenSaverActiveChanged( bool ) ) );
  }

  if( m_systemBus.isConnected() )
  {
    m_settled = false;
    m_firstReadTimer.setSingleShot( true );
    m_firstReadTimer.setInterval( c_firstReadMsecs );
    connect( &m_firstReadTimer, &QTimer::timeout, this, [ this ]() { settle( "no answer from logind in time" ); } );
    m_firstReadTimer.start();
    findSession();
    return;
  }
  m_followed = true;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "has no system bus: only the screen saver is followed";
}

bool FreedesktopSessionProbe::isActive() const
{
  return m_active;
}

QString FreedesktopSessionProbe::reason() const
{
  return m_reason;
}

bool FreedesktopSessionProbe::isSettled() const
{
  return m_settled;
}

void FreedesktopSessionProbe::settle( const char* why )
{
  m_firstReadTimer.stop();
  if( m_settled )
    return;
  m_settled = true;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "settled:" << why << "-- the session is" << ( m_active ? "active" : "inactive" );
  emit settled();
}

void FreedesktopSessionProbe::setLockConfirmMsecs( int msecs )
{
  m_lockConfirmTimer.setInterval( msecs );
}

void FreedesktopSessionProbe::onSessionPropertiesChanged( const QString& interface_name, const QVariantMap& changed_properties, const QStringList& invalidated_properties )
{
  if( !m_followed || interface_name != c_logindSessionInterface )
    return;
  if( invalidated_properties.contains( c_activeProperty ) || invalidated_properties.contains( c_lockedHintProperty ) )
    readSession();
  takeSessionProperties( changed_properties );
}

void FreedesktopSessionProbe::onLockRequested()
{
  if( !m_followed )
    return;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "hears logind's Lock";
  m_lockRequested = true;
  m_lockConfirmTimer.start();
  decide( QStringLiteral( "lockRequested" ) );
}

void FreedesktopSessionProbe::onUnlockRequested()
{
  if( !m_followed )
    return;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "hears logind's Unlock";
  m_lockRequested = false;
  m_lockConfirmTimer.stop();
  decide( QStringLiteral( "unlockRequested" ) );
}

void FreedesktopSessionProbe::onScreenSaverActiveChanged( bool active )
{
  if( !m_followed )
    return;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "hears the screen saver active:" << active;
  m_screenSaverActive = active;
  decide( active ? QStringLiteral( "screenSaver" ) : QStringLiteral( "screenSaverOff" ) );
}

void FreedesktopSessionProbe::onLockUnconfirmed()
{
  qCDebug( lcUi ) << qPrintable( objectName() ) << "heard no lock follow logind's Lock within" << m_lockConfirmTimer.interval() << "ms";
  m_lockRequested = false;
  decide( QStringLiteral( "lockUnconfirmed" ) );
}

void FreedesktopSessionProbe::onSessionFirstRead( const QVariantMap& properties )
{
  m_sessionRead = true;
  if( !isOurScreen( properties ) )
  {
    m_followed = false;
    qCDebug( lcUi ) << qPrintable( objectName() ) << "follows nothing: logind's session is" << properties.value( c_typeProperty ).toString()
                    << properties.value( c_displayProperty ).toString() << "but this process draws on" << m_platformName << m_xDisplay;
    settle( "logind's session is not the one drawn on" );
    return;
  }
  m_followed = true;
  takeSessionProperties( properties );
  settle( "logind's first read" );
}

void FreedesktopSessionProbe::findSession()
{
  QDBusMessage call = QDBusMessage::createMethodCall( c_logindService, c_logindPath, c_logindManagerInterface, QStringLiteral( "GetSession" ) );
  call << QStringLiteral( "auto" ); // this process's session, else the user's graphical one
  call.setAutoStartService( false );
  auto* watcher = new QDBusPendingCallWatcher( m_systemBus.asyncCall( call ), this );
  connect( watcher, &QDBusPendingCallWatcher::finished, this, [ this ]( QDBusPendingCallWatcher* finished_call )
  {
    const QDBusPendingReply<QDBusObjectPath> reply = *finished_call;
    finished_call->deleteLater();
    if( reply.isError() )
    {
      m_followed = true;
      qCDebug( lcUi ) << qPrintable( objectName() ) << "finds no logind session:" << qPrintable( reply.error().message() ) << "-- only the screen saver is followed";
      settle( "no logind session" );
      return;
    }
    followSession( reply.value().path() );
  } );
}

void FreedesktopSessionProbe::followSession( const QString& session_path )
{
  m_sessionPath = session_path;
  qCDebug( lcUi ) << qPrintable( objectName() ) << "reads logind's session" << m_sessionPath;
  m_systemBus.connect( c_logindService, m_sessionPath, c_propertiesInterface, QStringLiteral( "PropertiesChanged" ),
                       this, SLOT( onSessionPropertiesChanged( QString, QVariantMap, QStringList ) ) );
  m_systemBus.connect( c_logindService, m_sessionPath, c_logindSessionInterface, QStringLiteral( "Lock" ), this, SLOT( onLockRequested() ) );
  m_systemBus.connect( c_logindService, m_sessionPath, c_logindSessionInterface, QStringLiteral( "Unlock" ), this, SLOT( onUnlockRequested() ) );
  readSession();
}

void FreedesktopSessionProbe::readSession()
{
  if( m_sessionPath.isEmpty() )
    return;

  QDBusMessage call = QDBusMessage::createMethodCall( c_logindService, m_sessionPath, c_propertiesInterface, QStringLiteral( "GetAll" ) );
  call << c_logindSessionInterface;
  call.setAutoStartService( false );
  auto* watcher = new QDBusPendingCallWatcher( m_systemBus.asyncCall( call ), this );
  connect( watcher, &QDBusPendingCallWatcher::finished, this, [ this ]( QDBusPendingCallWatcher* finished_call )
  {
    const QDBusPendingReply<QVariantMap> reply = *finished_call;
    finished_call->deleteLater();
    if( reply.isError() )
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << "cannot read logind's session:" << qPrintable( reply.error().message() );
      settle( "logind's session unreadable" );
      return;
    }
    if( m_sessionRead )
      takeSessionProperties( reply.value() );
    else
      onSessionFirstRead( reply.value() );
  } );
}

bool FreedesktopSessionProbe::isOurScreen( const QVariantMap& properties ) const
{
  const QString type = properties.value( c_typeProperty ).toString();
  if( m_platformName.startsWith( QLatin1String( "wayland" ) ) )
    return type == QLatin1String( "wayland" );
  return m_platformName == QLatin1String( "xcb" ) && type == QLatin1String( "x11" )
         && withoutScreen( properties.value( c_displayProperty ).toString() ) == withoutScreen( m_xDisplay );
}

void FreedesktopSessionProbe::takeSessionProperties( const QVariantMap& properties )
{
  // Active first: a lock on a console of its own changes it alone.
  if( properties.contains( c_activeProperty ) )
  {
    m_sessionActive = properties.value( c_activeProperty ).toBool();
    qCDebug( lcUi ) << qPrintable( objectName() ) << "hears the session's Active:" << m_sessionActive;
    decide( m_sessionActive ? QStringLiteral( "sessionActive" ) : QStringLiteral( "sessionInactive" ) );
  }
  if( properties.contains( c_lockedHintProperty ) )
  {
    m_lockedHint = properties.value( c_lockedHintProperty ).toBool();
    qCDebug( lcUi ) << qPrintable( objectName() ) << "hears the session's LockedHint:" << m_lockedHint;
    decide( m_lockedHint ? QStringLiteral( "locked" ) : QStringLiteral( "unlocked" ) );
  }
}

void FreedesktopSessionProbe::decide( const QString& reason )
{
  const bool lasting_inactive = !m_sessionActive || m_lockedHint || m_screenSaverActive;
  if( m_lockRequested && lasting_inactive )
  {
    // Confirmed: the lasting source decides from now on, its return included.
    m_lockRequested = false;
    m_lockConfirmTimer.stop();
  }

  const bool active = !lasting_inactive && !m_lockRequested;
  if( active == m_active )
    return;

  m_active = active;
  m_reason = reason;
  emit activeChanged();
}
