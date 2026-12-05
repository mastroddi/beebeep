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

#include "SystemPowerWatcher.h"
#include "MainThreadStage.h"
#include "Log.h"

void SystemPowerWatcher::setSuspendHold( std::function<void()> hold )
{
  m_suspendHold = std::move( hold );
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  if( m_suspendHold )
    takeSleepInhibitor();
  else
    m_sleepInhibitor = QDBusUnixFileDescriptor();
#endif
}

void SystemPowerWatcher::runSuspendHold()
{
  if( m_suspendHold )
    m_suspendHold();
}

#if defined( Q_OS_WIN )

#include "SystemEventWindow.h"

SystemPowerWatcher::SystemPowerWatcher( SystemEventWindow* p_system_event_window, QObject* parent )
  : QObject( parent ),
    mp_systemEventWindow( p_system_event_window )
{
  setObjectName( "SystemPowerWatcher" );
  if( !mp_systemEventWindow )
  {
    mp_ownedSystemEventWindow = std::make_unique<SystemEventWindow>();
    mp_systemEventWindow = mp_ownedSystemEventWindow.get();
  }

  connect( mp_systemEventWindow, &SystemEventWindow::powerSuspending, this, &SystemPowerWatcher::onPowerSuspending );
  connect( mp_systemEventWindow, &SystemEventWindow::powerResumedAutomatically, this, [this]() { onPowerResumed( "PBT_APMRESUMEAUTOMATIC" ); } );
  connect( mp_systemEventWindow, &SystemEventWindow::powerResumedByUser, this, [this]() { onPowerResumed( "PBT_APMRESUMESUSPEND" ); } );

  if( mp_systemEventWindow->isValid() )
    qCDebug( lcApp ) << qPrintable( objectName() ) << "receives WM_POWERBROADCAST through"
                     << ( mp_ownedSystemEventWindow ? "a hidden window of its own" : "the process's hidden window" );
}

SystemPowerWatcher::~SystemPowerWatcher() = default;

quintptr SystemPowerWatcher::nativeWindowHandle() const noexcept
{
  return mp_systemEventWindow->nativeHandle();
}

void SystemPowerWatcher::onPowerSuspending()
{
  if( m_isSuspended )
  {
    qCDebug( lcApp ) << qPrintable( objectName() ) << "ignoring PBT_APMSUSPEND: already suspended";
    return;
  }

  m_isSuspended = true;
  qCDebug( lcApp ) << qPrintable( objectName() ) << "received PBT_APMSUSPEND -- the system is suspending";
  runSuspendHold(); // Windows waits for this handler to return
  emit systemSuspending();
}

void SystemPowerWatcher::onPowerResumed( const char* resume_kind )
{
  if( !m_isSuspended )
  {
    qCDebug( lcApp ) << qPrintable( objectName() ) << "ignoring" << resume_kind << ": not suspended, or already resumed";
    return;
  }

  m_isSuspended = false;
  qCDebug( lcApp ) << qPrintable( objectName() ) << "received" << resume_kind << "-- the system has resumed";
  emit systemResumed();
}

#elif defined( Q_OS_MACOS ) && !defined( Q_OS_IOS )

#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOMessage.h>
#include <IOKit/pwr_mgt/IOPMLib.h>

#include "WorkspaceWakeObserver.h"

void SystemPowerWatcher::handlePowerMessage( void* ref_con, unsigned int service, unsigned int message_type, void* message_argument )
{
  Q_UNUSED( service )

  auto* watcher = static_cast<SystemPowerWatcher*>( ref_con );

  switch( message_type )
  {
  case kIOMessageCanSystemSleep:
    // Applications get a chance here to deny idle sleep via
    // IOCancelPowerChange; this project never does -- see the class
    // comment for why nothing needs to delay sleep.
    IOAllowPowerChange( watcher->m_ioRootPort, reinterpret_cast<long>( message_argument ) );
    break;
  case kIOMessageSystemWillSleep:
    // The sleep waits for the acknowledgement: the hold goes first.
    watcher->runSuspendHold();
    emit watcher->systemSuspending();
    IOAllowPowerChange( watcher->m_ioRootPort, reinterpret_cast<long>( message_argument ) );
    break;
  case kIOMessageSystemHasPoweredOn:
    emit watcher->systemResumed();
    break;
  default:
    break;
  }
}

SystemPowerWatcher::SystemPowerWatcher( SystemEventWindow* p_system_event_window, QObject* parent )
  : QObject( parent )
{
  Q_UNUSED( p_system_event_window )

  IONotificationPortRef notify_port_ref = nullptr;
  m_ioRootPort = IORegisterForSystemPower( this, &notify_port_ref, &SystemPowerWatcher::handlePowerMessage, &m_notifierObject );

  if( m_ioRootPort == 0 )
  {
    qCWarning( lcApp ) << "SystemPowerWatcher failed to register for system power notifications";
    return;
  }

  mp_notifyPort = notify_port_ref;
  CFRunLoopAddSource( CFRunLoopGetCurrent(), IONotificationPortGetRunLoopSource( notify_port_ref ), kCFRunLoopCommonModes );
  qCDebug( lcApp ) << "SystemPowerWatcher registered for IOKit system power notifications";

  mp_workspaceWakeObserver = std::make_unique<WorkspaceWakeObserver>();
  connect( mp_workspaceWakeObserver.get(), &WorkspaceWakeObserver::woke, this, &SystemPowerWatcher::wakeObserved );
}

SystemPowerWatcher::~SystemPowerWatcher()
{
  if( mp_notifyPort )
  {
    IONotificationPortRef notify_port_ref = mp_notifyPort;
    CFRunLoopRemoveSource( CFRunLoopGetCurrent(), IONotificationPortGetRunLoopSource( notify_port_ref ), kCFRunLoopCommonModes );
    IODeregisterForSystemPower( &m_notifierObject );
    IONotificationPortDestroy( notify_port_ref );
    IOServiceClose( m_ioRootPort );
  }
}

#elif defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )

#include <QDBusConnection>
#include <QDBusMessage>

namespace
{

constexpr int c_inhibitCallTimeoutMsecs = 2000; // a local bus answers in milliseconds: this is only for a stuck logind

/**
 * logind's name on the bus: PrepareForSleep counts only from its owner. **Deliberately a sender filter**: any process may
 * send a signal on the system bus, and one that matched on path, interface and member alone made every BeeBEEP on the
 * machine say Bye and drop its links when a test sent it.
 */
const QString c_logindService = QStringLiteral( "org.freedesktop.login1" );

} // anonymous namespace

SystemPowerWatcher::SystemPowerWatcher( SystemEventWindow* p_system_event_window, QObject* parent )
  : SystemPowerWatcher( QDBusConnection::systemBus(), parent )
{
  Q_UNUSED( p_system_event_window )
}

SystemPowerWatcher::SystemPowerWatcher( const QDBusConnection& signal_bus, QObject* parent )
  : QObject( parent )
  , m_signalBus( signal_bus )
{
  const bool connected = m_signalBus.connect(
    c_logindService,
    QStringLiteral( "/org/freedesktop/login1" ),
    QStringLiteral( "org.freedesktop.login1.Manager" ),
    QStringLiteral( "PrepareForSleep" ),
    this,
    SLOT( onPrepareForSleep( bool ) ) );

  setObjectName( "SystemPowerWatcher" );
  if( connected )
    qCDebug( lcApp ) << "SystemPowerWatcher connected to logind's PrepareForSleep signal";
  else
    qCWarning( lcApp ) << "SystemPowerWatcher failed to connect to logind's PrepareForSleep signal"
                        << "-- is systemd-logind running on the system bus?";
}

SystemPowerWatcher::~SystemPowerWatcher()
{
  m_signalBus.disconnect(
    c_logindService,
    QStringLiteral( "/org/freedesktop/login1" ),
    QStringLiteral( "org.freedesktop.login1.Manager" ),
    QStringLiteral( "PrepareForSleep" ),
    this,
    SLOT( onPrepareForSleep( bool ) ) );
}

void SystemPowerWatcher::takeSleepInhibitor()
{
  if( m_sleepInhibitor.isValid() || m_sleepInhibitorRefused )
    return;

  QDBusMessage call = QDBusMessage::createMethodCall( c_logindService, QStringLiteral( "/org/freedesktop/login1" ),
                                                      QStringLiteral( "org.freedesktop.login1.Manager" ), QStringLiteral( "Inhibit" ) );
  call << QStringLiteral( "sleep" ) << QStringLiteral( "BeeBEEP" ) << QStringLiteral( "telling the network it is leaving" ) << QStringLiteral( "delay" );
  const MainThreadStage stage( "asking logind for the sleep inhibitor" ); // a blocking call, bounded by its timeout
  const QDBusMessage reply = QDBusConnection::systemBus().call( call, QDBus::Block, c_inhibitCallTimeoutMsecs );
  if( reply.type() == QDBusMessage::ReplyMessage && !reply.arguments().isEmpty() )
    m_sleepInhibitor = reply.arguments().constFirst().value<QDBusUnixFileDescriptor>();
  if( m_sleepInhibitor.isValid() )
  {
    qCDebug( lcApp ) << qPrintable( objectName() ) << "holds logind's delay inhibitor: the sleep waits for the Bye";
    return;
  }

  m_sleepInhibitorRefused = true;
  qCWarning( lcApp ) << qPrintable( objectName() ) << "logind gave no delay inhibitor (" << qPrintable( reply.errorName() ) << qPrintable( reply.errorMessage() )
                     << ") -- the system may sleep before the Bye leaves; not asked again";
}

void SystemPowerWatcher::onPrepareForSleep( bool is_about_to_sleep )
{
  if( is_about_to_sleep )
  {
    runSuspendHold();
    emit systemSuspending();
    m_sleepInhibitor = QDBusUnixFileDescriptor(); // the sleep may go now
  }
  else
  {
    if( m_suspendHold )
      takeSleepInhibitor(); // for the next one
    emit systemResumed();
  }
}

#else

// Harmless no-op: Android/iOS (mobile's own lifecycle goes through
// Qt::ApplicationState instead, see onApplicationStateChanged() in src/app/Main.cpp)
// and any other platform this project does not target.
SystemPowerWatcher::SystemPowerWatcher( SystemEventWindow* p_system_event_window, QObject* parent )
  : QObject( parent )
{
  Q_UNUSED( p_system_event_window )
}

SystemPowerWatcher::~SystemPowerWatcher() = default;

#endif
