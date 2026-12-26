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

#include "FreedesktopNotifier.h"
#include "FreedesktopNotificationIcon.h"
#include "Log.h"
#include "TrayText.h"

#include <QCoreApplication>
#include <QStandardPaths>
#include <QTimer>

#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QVariantMap>

#include <chrono>

namespace
{
const QString c_service = QStringLiteral( "org.freedesktop.Notifications" );
const QString c_path = QStringLiteral( "/org/freedesktop/Notifications" );
const QString c_interface = QStringLiteral( "org.freedesktop.Notifications" );
constexpr int c_defaultTimeout = -1; // the daemon's own
constexpr auto c_activationTokenVariable = "XDG_ACTIVATION_TOKEN"; ///< Where Qt's Wayland platform looks for a token given by others.
constexpr std::chrono::seconds c_activationTokenLife{ 2 }; ///< A click's window asks for the focus at once: past this nobody will.
}

FreedesktopNotifier::FreedesktopNotifier( const QDBusConnection& bus, DesktopNotifier* p_fallback, const QString& platform_name, QObject* parent )
 : DesktopNotifier( parent ),
   m_bus( bus ),
   mp_fallback( p_fallback ),
   m_takesActivationTokens( platform_name.startsWith( QLatin1String( "wayland" ) ) )
{
  setObjectName( QStringLiteral( "FreedesktopNotifier" ) );

  if( mp_fallback )
    connect( mp_fallback, &DesktopNotifier::clicked, this, &DesktopNotifier::clicked );

  if( !m_bus.isConnected() )
  {
    qCWarning( lcUi ) << qPrintable( objectName() ) << "has no session bus -- every notification goes to the tray";
    return;
  }

  // The icon, decided once: the installed theme's, or the logo in the cache.
  const bool theme_has_icon = FreedesktopNotificationIcon::themeHasIcon();
  const QString cached_icon_path = theme_has_icon ? QString()
    : FreedesktopNotificationIcon::cachedIconPath( QStandardPaths::writableLocation( QStandardPaths::CacheLocation ), QCoreApplication::applicationVersion() );
  FreedesktopNotificationIcon::apply( theme_has_icon, cached_icon_path, m_appIcon, m_iconHints );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "names the icon" << m_appIcon;

  if( m_takesActivationTokens )
    m_bus.connect( c_service, c_path, c_interface, QStringLiteral( "ActivationToken" ), this, SLOT( onActivationToken( uint, QString ) ) );
  m_bus.connect( c_service, c_path, c_interface, QStringLiteral( "ActionInvoked" ), this, SLOT( onActionInvoked( uint, QString ) ) );
  m_bus.connect( c_service, c_path, c_interface, QStringLiteral( "NotificationClosed" ), this, SLOT( onNotificationClosed( uint, uint ) ) );

  // Whether a body's markup is rendered decides how a peer's words are handed over; whether it sounds, whether the
  // system's own sound may be chosen. Asked at start, and again when another daemon takes the name.
  auto* daemon_watcher = new QDBusServiceWatcher( c_service, m_bus, QDBusServiceWatcher::WatchForOwnerChange, this );
  connect( daemon_watcher, &QDBusServiceWatcher::serviceOwnerChanged, this, [ this ]()
  {
    m_daemonReadsMarkup = true; // a new one's answer is not in yet: the safe guess again, never the old one's
    askCapabilities();
  } );
  askCapabilities();
}

void FreedesktopNotifier::askCapabilities()
{
  auto* capabilities = new QDBusPendingCallWatcher( m_bus.asyncCall( QDBusMessage::createMethodCall( c_service, c_path, c_interface, QStringLiteral( "GetCapabilities" ) ) ), this );
  connect( capabilities, &QDBusPendingCallWatcher::finished, this, [ this ]( QDBusPendingCallWatcher* finished_call )
  {
    const QDBusPendingReply<QStringList> reply = *finished_call;
    finished_call->deleteLater();
    onCapabilities( reply.isError() ? QStringList() : reply.value() ); // no daemon: nothing sounds
  } );
}

QString FreedesktopNotifier::shownBody( const QString& text, bool daemon_reads_markup )
{
  if( !daemon_reads_markup )
    return text;
  QString escaped = text;
  escaped.replace( QLatin1Char( '&' ), QStringLiteral( "&amp;" ) ); // first, or the two below would be escaped twice
  escaped.replace( QLatin1Char( '<' ), QStringLiteral( "&lt;" ) );
  escaped.replace( QLatin1Char( '>' ), QStringLiteral( "&gt;" ) );
  return escaped;
}

void FreedesktopNotifier::onCapabilities( const QStringList& capabilities )
{
  if( !capabilities.isEmpty() )
    m_daemonReadsMarkup = capabilities.contains( QStringLiteral( "body-markup" ) );
  const bool sounds = capabilities.contains( QStringLiteral( "sound" ) );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "the daemon" << ( m_daemonReadsMarkup ? "reads" : "does not read" ) << "markup in a body and"
                  << ( sounds ? "plays" : "does not play" ) << "a sound";
  if( sounds == m_daemonSounds )
    return;
  m_daemonSounds = sounds;
  emit systemSoundAvailabilityChanged();
}

void FreedesktopNotifier::show( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid )
{
  if( !m_bus.isConnected() )
  {
    onNotifyFailed( title, text, chat_id, message_uuid );
    return;
  }

  QVariantMap hints = notificationHints( systemSoundForNext() );
  hints.insert( m_iconHints );
  QDBusMessage call = QDBusMessage::createMethodCall( c_service, c_path, c_interface, QStringLiteral( "Notify" ) );
  call << QStringLiteral( "BeeBEEP" )                                    // app_name
       << uint( 0 )                                                      // replaces_id
       << m_appIcon                                                      // the theme's name, or the cached logo's URI
       << title << shownBody( text, m_daemonReadsMarkup ) // the summary is plain text by the specification
       //: A button: the verb.
       << QStringList( { QStringLiteral( "default" ), tr( "Open" ) } )   // a click on the notification itself
       << hints
       << c_defaultTimeout;

  auto* watcher = new QDBusPendingCallWatcher( m_bus.asyncCall( call ), this );
  connect( watcher, &QDBusPendingCallWatcher::finished, this, [ this, title, text, chat_id, message_uuid ]( QDBusPendingCallWatcher* finished_call )
  {
    const QDBusPendingReply<uint> reply = *finished_call;
    finished_call->deleteLater();
    if( reply.isError() )
    {
      qCDebug( lcUi ) << qPrintable( objectName() ) << "found no notification daemon (" << reply.error().name() << ")";
      onNotifyFailed( title, text, chat_id, message_uuid );
      return;
    }
    onNotified( reply.value(), chat_id, message_uuid );
  } );
}

QVariantMap FreedesktopNotifier::notificationHints( bool system_sound )
{
  QVariantMap hints{
    { QStringLiteral( "desktop-entry" ), QStringLiteral( "beebeep" ) },
    { QStringLiteral( "category" ), QStringLiteral( "im.received" ) }
  };
  if( system_sound )
    hints.insert( QStringLiteral( "sound-name" ), QStringLiteral( "message-new-instant" ) ); // the sound theme's, as the daemon plays it
  else
    hints.insert( QStringLiteral( "suppress-sound" ), true ); // the beep is NotificationSound's
  return hints;
}

bool FreedesktopNotifier::playsItsOwnSound() const noexcept
{
  return false;
}

bool FreedesktopNotifier::canPlaySystemSound() const noexcept
{
  return m_daemonSounds;
}

void FreedesktopNotifier::onNotified( uint notification_id, VNumber chat_id, const QUuid& message_uuid )
{
  m_targets.insert( notification_id, qMakePair( chat_id, message_uuid ) );
}

void FreedesktopNotifier::onNotifyFailed( const QString& title, const QString& text, VNumber chat_id, const QUuid& message_uuid )
{
  if( mp_fallback )
    mp_fallback->show( TrayText::withoutMarkup( title ), TrayText::withoutMarkup( text ), chat_id, message_uuid ); // the tray, where no daemon answers
}

void FreedesktopNotifier::withdraw( const QUuid& message_uuid )
{
  for( auto it = m_targets.begin(); it != m_targets.end(); )
  {
    if( it.value().second != message_uuid )
    {
      ++it;
      continue;
    }
    if( m_bus.isConnected() )
    {
      QDBusMessage call = QDBusMessage::createMethodCall( c_service, c_path, c_interface, QStringLiteral( "CloseNotification" ) );
      call << static_cast<uint>( it.key() );
      m_bus.asyncCall( call ); // nothing to wait for: an id the daemon no longer shows is no error worth a line
    }
    m_activationTokens.remove( it.key() );
    it = m_targets.erase( it );
  }
}

int FreedesktopNotifier::pendingCount() const noexcept
{
  return static_cast<int>( m_targets.size() );
}

void FreedesktopNotifier::onActionInvoked( uint notification_id, const QString& action_key )
{
  Q_UNUSED( action_key ) // only "default" is offered; any click opens the chat
  const auto it = m_targets.constFind( notification_id );
  if( it == m_targets.constEnd() )
    return; // another application's notification, or one already handled

  const QPair<VNumber, QUuid> target = it.value();
  m_targets.erase( it );
  handOver( m_activationTokens.take( notification_id ) );
  emit clicked( target.first, target.second );
}

void FreedesktopNotifier::onActivationToken( uint notification_id, const QString& token )
{
  if( m_takesActivationTokens && m_targets.contains( notification_id ) ) // the signal reaches every program on the bus
    m_activationTokens.insert( notification_id, token );
}

void FreedesktopNotifier::handOver( const QString& token )
{
  if( token.isEmpty() )
    return; // a daemon that gives none: the focus is asked for as before
  qputenv( c_activationTokenVariable, token.toUtf8() );
  QTimer::singleShot( c_activationTokenLife, this, [ token ]()
  {
    if( qEnvironmentVariable( c_activationTokenVariable ) == token )
      qunsetenv( c_activationTokenVariable );
  } );
}

void FreedesktopNotifier::onNotificationClosed( uint notification_id, uint reason )
{
  Q_UNUSED( reason )
  m_targets.remove( notification_id );
  m_activationTokens.remove( notification_id );
}
