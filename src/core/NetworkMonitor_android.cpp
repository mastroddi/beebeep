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

#include "NetworkMonitor.h"
#include "Log.h"

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QList>
#include <QMutex>

#include <atomic>

namespace
{
  constexpr const char* c_watcherClass = "net/beebeep/beebeep/BeeNetworkWatcher";

  /** What the Java watcher said last: set on Android's connectivity thread, read on any. */
  std::atomic<bool> s_hasDefaultNetwork{ false };

  /** Every NetworkMonitor alive, told of each change: added and removed by its constructor and destructor. */
  QMutex s_monitorsMutex;
  QList<NetworkMonitor*> s_monitors;

  /** BeeNetworkWatcher.nativeDefaultNetworkChanged(), on Android's thread: queued to each monitor's own. */
  void JNICALL nativeDefaultNetworkChanged( JNIEnv*, jclass, jboolean has_default_network )
  {
    s_hasDefaultNetwork.store( has_default_network );
    const QMutexLocker locker( &s_monitorsMutex );
    for( NetworkMonitor* p_monitor : std::as_const( s_monitors ) )
      QMetaObject::invokeMethod( p_monitor, "onReachabilityChanged", Qt::QueuedConnection );
  }

  /** Registers the native method and starts the Java watcher, once per process; false if either failed. */
  bool startWatcher()
  {
    static const bool c_started = []
    {
      static const JNINativeMethod c_methods[] = { { "nativeDefaultNetworkChanged", "(Z)V", reinterpret_cast<void*>( nativeDefaultNetworkChanged ) } };
      QJniEnvironment env;
      if( !env.registerNativeMethods( c_watcherClass, c_methods, 1 ) )
        return false;
      const auto context = QNativeInterface::QAndroidApplication::context();
      return static_cast<bool>( QJniObject::callStaticMethod<jboolean>( c_watcherClass, "start", "(Landroid/content/Context;)Z", context.object<jobject>() ) );
    }();
    return c_started;
  }
}

NetworkMonitor::NetworkMonitor( QObject* parent )
  : QObject( parent )
{
  setObjectName( "NetworkMonitor" );

  {
    const QMutexLocker locker( &s_monitorsMutex );
    s_monitors.append( this );
  }

  if( !startWatcher() )
  {
    qCWarning( lcNetwork ) << qPrintable( objectName() ) << "could not start" << c_watcherClass
                            << "-- network availability will not be detected";
    return;
  }

  m_wasOnline = isOnline();
}

NetworkMonitor::~NetworkMonitor()
{
  const QMutexLocker locker( &s_monitorsMutex );
  s_monitors.removeOne( this );
}

bool NetworkMonitor::isOnline() const
{
  return s_hasDefaultNetwork.load();
}
