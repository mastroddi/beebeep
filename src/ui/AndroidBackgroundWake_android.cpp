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


#include "AndroidBackgroundWake.h"
#include "Log.h"
#include "NativeCallRoute.h"

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

namespace
{
  constexpr const char* c_wakeClass = "net/beebeep/beebeep/BeeWake";

  /** Where a wake goes: AndroidBackgroundWake::setWakeReceiver(). */
  NativeCallRoute s_wakeRoute;

  /** BeeWake.nativeWake(), on Android's main thread: posted to the receiver's. */
  void JNICALL nativeWake( JNIEnv*, jclass )
  {
    if( !s_wakeRoute.post() )
      qCDebug( lcUi ) << "AndroidBackgroundWake a wake before its receiver is set -- dropped";
  }
}

AndroidBackgroundWake::AndroidBackgroundWake( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "AndroidBackgroundWake" ) );
  static const JNINativeMethod c_methods[] = { { "nativeWake", "()V", reinterpret_cast<void*>( nativeWake ) } };
  QJniEnvironment env;
  if( !env.registerNativeMethods( c_wakeClass, c_methods, 1 ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not register the native method of" << c_wakeClass;
}

AndroidBackgroundWake::~AndroidBackgroundWake()
{
  s_wakeRoute.clear();
}

void AndroidBackgroundWake::setWakeReceiver( QObject* context, std::function<void()> act )
{
  if( context == nullptr )
    s_wakeRoute.clear();
  else
    s_wakeRoute.set( context, std::move( act ) );
}

void AndroidBackgroundWake::configure( const WakeConfig& wake_config )
{
  qCDebug( lcUi ) << qPrintable( objectName() ) << "wakes every" << wake_config.backgroundWakeIntervalMsecs << "ms while the service runs (0: none), the CPU held at most"
                  << wake_config.backgroundWakeHoldMsecs << "ms";
  QJniObject::callStaticMethod<void>( c_wakeClass, "configure", "(Landroid/content/Context;JJ)V",
                                      QNativeInterface::QAndroidApplication::context().object<jobject>(),
                                      static_cast<jlong>( wake_config.backgroundWakeIntervalMsecs ),
                                      static_cast<jlong>( wake_config.backgroundWakeHoldMsecs ) );
}

void AndroidBackgroundWake::release()
{
  QJniObject::callStaticMethod<void>( c_wakeClass, "release", "()V" );
}
