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

#include "AndroidForegroundService.h"
#include "ForegroundServiceNotice.h"
#include "Log.h"
#include "NativeCallRoute.h"

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>

namespace
{
  constexpr const char* c_serviceClass = "net/beebeep/beebeep/BeeForegroundService";

  /** Where the notification's Hang up goes, with its session: AndroidForegroundService::routeHangUp(). */
  NativeCallRoute s_hangUpRoute;
  /** Where its Quit goes: the instance's quitRequested(), set and cleared by its constructor and destructor. */
  NativeCallRoute s_quitRoute;

  /** BeeForegroundService.nativeHangUp(), on Android's main thread: posted to the hang-up's receiver. */
  void JNICALL nativeHangUp( JNIEnv*, jclass )
  {
    if( !s_hangUpRoute.post() )
      qCDebug( lcUi ) << "AndroidForegroundService a Hang up with no call shown or no receiver -- dropped";
  }

  /** BeeForegroundService.nativeQuit(), on Android's main thread: queued to the instance's own. */
  void JNICALL nativeQuit( JNIEnv*, jclass )
  {
    s_quitRoute.post();
  }
}

AndroidForegroundService::AndroidForegroundService( QObject* parent )
 : QObject( parent )
{
  setObjectName( QStringLiteral( "AndroidForegroundService" ) );
  static const JNINativeMethod c_methods[] = { { "nativeHangUp", "()V", reinterpret_cast<void*>( nativeHangUp ) },
                                                { "nativeQuit", "()V", reinterpret_cast<void*>( nativeQuit ) } };
  QJniEnvironment env;
  if( !env.registerNativeMethods( c_serviceClass, c_methods, 2 ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not register the native methods of" << c_serviceClass;
  s_quitRoute.set( this, [ this ]() { emit quitRequested(); } );
}

AndroidForegroundService::~AndroidForegroundService()
{
  s_quitRoute.clear();
  s_hangUpRoute.clear();
}

void AndroidForegroundService::setHangUpReceiver( QObject* context, std::function<void( const QUuid& session_id )> hang_up )
{
  mp_hangUpContext = context;
  m_hangUp = std::move( hang_up );
  routeHangUp();
}

void AndroidForegroundService::routeHangUp()
{
  if( !mp_hangUpContext || !m_hangUp || m_shownSessionId.isNull() )
  {
    s_hangUpRoute.clear();
    return;
  }
  s_hangUpRoute.set( mp_hangUpContext.data(), [ hang_up = m_hangUp, session_id = m_shownSessionId ]() { hang_up( session_id ); } );
}

bool AndroidForegroundService::show( const ForegroundServiceNotice& notice )
{
  const auto context = QNativeInterface::QAndroidApplication::context();
  const jboolean shown = QJniObject::callStaticMethod<jboolean>(
    c_serviceClass, "show", "(Landroid/content/Context;ZLjava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;JLjava/lang/String;)Z",
    context.object<jobject>(), static_cast<jboolean>( notice.withMicrophone ), QJniObject::fromString( notice.title ).object<jstring>(),
    QJniObject::fromString( notice.text ).object<jstring>(), QJniObject::fromString( notice.actionText ).object<jstring>(),
    QJniObject::fromString( notice.channelName ).object<jstring>(), static_cast<jlong>( notice.startedAtMsecs ),
    QJniObject::fromString( notice.stoppedText ).object<jstring>() );
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( shown ? "shows" : "could not show" ) << "the foreground service's notice"
                  << ( notice.withMicrophone ? "with the microphone" : "" );
  m_shownSessionId = shown && notice.withMicrophone ? notice.sessionId : QUuid();
  routeHangUp();
  return shown;
}

void AndroidForegroundService::stop()
{
  const auto context = QNativeInterface::QAndroidApplication::context();
  QJniObject::callStaticMethod<void>( c_serviceClass, "stop", "(Landroid/content/Context;)V", context.object<jobject>() );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "stopped the foreground service";
  m_shownSessionId = QUuid();
  routeHangUp();
}
