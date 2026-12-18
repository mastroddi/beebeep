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
#include "AndroidSystemBanner.h"
#include "Log.h"

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QMutex>
#include <QMutexLocker>

namespace
{
  constexpr const char* c_bannerClass = "net/beebeep/beebeep/BeeSystemBanner";
  /** What was tapped, as BeeSystemBanner says it. */
  constexpr jint c_tappedText = 1;
  constexpr jint c_tappedAction = 2;

  /** The one instance, for the native method; used under the mutex, which the destructor takes too. */
  AndroidSystemBanner* s_instance = nullptr;
  QMutex s_instanceMutex;

  /** BeeSystemBanner.nativeTapped(), on Android's main thread: queued to the instance's own. */
  void JNICALL nativeTapped( JNIEnv*, jclass, jint what )
  {
    const QMutexLocker lock( &s_instanceMutex );
    AndroidSystemBanner* p_banner = s_instance;
    if( p_banner == nullptr )
      return;
    QMetaObject::invokeMethod( p_banner, [ p_banner, what ]()
    {
      if( !p_banner->isShown() )
        return; // gone meanwhile: its time ended as the finger came down
      if( what == c_tappedText )
        emit p_banner->tapped();
      else if( what == c_tappedAction )
        emit p_banner->actionTriggered();
      else
        p_banner->hide();
    }, Qt::QueuedConnection );
  }
}

AndroidSystemBanner::AndroidSystemBanner( QObject* parent )
 : SystemBanner( parent )
{
  setObjectName( QStringLiteral( "AndroidSystemBanner" ) );
  static const JNINativeMethod c_methods[] = { { "nativeTapped", "(I)V", reinterpret_cast<void*>( nativeTapped ) } };
  QJniEnvironment env;
  if( !env.registerNativeMethods( c_bannerClass, c_methods, 1 ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not register the native method of" << c_bannerClass;
  const QMutexLocker lock( &s_instanceMutex );
  s_instance = this;
}

AndroidSystemBanner::~AndroidSystemBanner()
{
  const QMutexLocker lock( &s_instanceMutex );
  s_instance = nullptr;
}

void AndroidSystemBanner::draw( const QString& text, const QString& action_text, const QString& close_name, const QColor& background, const QColor& ink )
{
  QJniObject::callStaticMethod<void>(
    c_bannerClass, "show", "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;II)V",
    QNativeInterface::QAndroidApplication::context().object<jobject>(), QJniObject::fromString( text ).object<jstring>(),
    QJniObject::fromString( action_text ).object<jstring>(), QJniObject::fromString( close_name ).object<jstring>(),
    static_cast<jint>( background.rgba() ), static_cast<jint>( ink.rgba() ) );
}

void AndroidSystemBanner::erase()
{
  QJniObject::callStaticMethod<void>( c_bannerClass, "hide", "()V" );
}
