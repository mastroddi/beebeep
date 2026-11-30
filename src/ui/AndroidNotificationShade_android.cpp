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


#include "AndroidNotificationShade.h"
#include "Log.h"

#include <QCoreApplication>
#include <QJniArray>
#include <QJniEnvironment>
#include <QJniObject>
#include <QMutex>
#include <QMutexLocker>

namespace
{
  constexpr const char* c_notificationsClass = "net/beebeep/beebeep/BeeNotifications";

  /**
   * The one instance, for the native methods: set and cleared by its constructor and destructor.
   * Read and posted to under s_instanceMutex, which the destructor takes too: a native on
   * Android's thread never posts to an instance its destructor has already let go.
   */
  AndroidNotificationShade* s_instance = nullptr;
  QMutex s_instanceMutex;

  /** BeeNotifications.nativeTapped(), on Android's main thread: queued to the instance's own. */
  void JNICALL nativeTapped( JNIEnv*, jclass, jlong chat_id, jstring message_uuid )
  {
    const QUuid uuid = QUuid::fromString( QJniObject( message_uuid ).toString() );
    const QMutexLocker lock( &s_instanceMutex );
    AndroidNotificationShade* p_shade = s_instance;
    if( p_shade == nullptr )
      return;
    QMetaObject::invokeMethod( p_shade, [ p_shade, chat_id, uuid ]()
    {
      qCDebug( lcUi ) << qPrintable( p_shade->objectName() ) << "a notification's tap opens chat" << chat_id << "at message"
                      << qPrintable( uuid.toString( QUuid::WithoutBraces ) );
      emit p_shade->tapped( static_cast<VNumber>( chat_id ), uuid );
    }, Qt::QueuedConnection );
  }

  /** BeeNotifications.nativeMarkAsRead(), on Android's main thread: queued to the instance's own. */
  void JNICALL nativeMarkAsRead( JNIEnv*, jclass, jlong chat_id )
  {
    const QMutexLocker lock( &s_instanceMutex );
    AndroidNotificationShade* p_shade = s_instance;
    if( p_shade == nullptr )
      return;
    QMetaObject::invokeMethod( p_shade, [ p_shade, chat_id ]() { emit p_shade->markAsReadTapped( static_cast<VNumber>( chat_id ) ); },
                               Qt::QueuedConnection );
  }

  [[nodiscard]] QJniObject context()
  {
    return QNativeInterface::QAndroidApplication::context();
  }
}

AndroidNotificationShade::AndroidNotificationShade( QObject* parent )
 : NotificationShadeInterface( parent )
{
  setObjectName( QStringLiteral( "AndroidNotificationShade" ) );
  static const JNINativeMethod c_methods[] = { { "nativeTapped", "(JLjava/lang/String;)V", reinterpret_cast<void*>( nativeTapped ) },
                                                { "nativeMarkAsRead", "(J)V", reinterpret_cast<void*>( nativeMarkAsRead ) } };
  QJniEnvironment env;
  if( !env.registerNativeMethods( c_notificationsClass, c_methods, 2 ) )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not register the native methods of" << c_notificationsClass;
  {
    const QMutexLocker lock( &s_instanceMutex );
    s_instance = this;
  }

  QJniObject::callStaticMethod<void>(
    c_notificationsClass, "setUp",
    "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)V",
    context().object<jobject>(), QJniObject::fromString( tr( "Private chats", "a notification channel in Android's settings" ) ).object<jstring>(),
    QJniObject::fromString( tr( "Groups", "a notification channel in Android's settings" ) ).object<jstring>(),
    QJniObject::fromString( tr( "Other", "a notification channel in Android's settings: reactions, plugins" ) ).object<jstring>(),
    QJniObject::fromString( tr( "Incoming calls", "a notification channel in Android's settings" ) ).object<jstring>(),
    QJniObject::fromString( tr( "You", "the local user in a chat's notification" ) ).object<jstring>(),
    QJniObject::fromString( tr( "New messages", "a notification on a locked screen that hides its content" ) ).object<jstring>(),
    QJniObject::fromString( tr( "Mark as read", "a chat notification's button" ) ).object<jstring>() );

  // A tap that started BeeBEEP waited in Java: it reaches tapped() once the event loop runs.
  QJniObject::callStaticMethod<void>( c_notificationsClass, "flushPendingTap", "()V" );
}

AndroidNotificationShade::~AndroidNotificationShade()
{
  const QMutexLocker lock( &s_instanceMutex );
  s_instance = nullptr;
}

void AndroidNotificationShade::postChat( VNumber chat_id, const QList<ChatNotice>& lines, int number, bool silent )
{
  if( lines.isEmpty() )
    return;
  QStringList senders;
  QStringList texts;
  QList<jlong> sent_at_msecs;
  for( const ChatNotice& line : lines )
  {
    senders.append( line.senderName );
    texts.append( line.text );
    sent_at_msecs.append( line.sentAt.toMSecsSinceEpoch() );
  }
  const ChatNotice& newest = lines.constLast();
  const QJniArray<jstring> senders_array( senders );
  const QJniArray<jstring> texts_array( texts );
  const QJniArray<jlong> sent_at_array( sent_at_msecs );
  QJniObject::callStaticMethod<void>(
    c_notificationsClass, "postChat", "(Landroid/content/Context;JLjava/lang/String;Z[Ljava/lang/String;[Ljava/lang/String;[JLjava/lang/String;IZ)V",
    context().object<jobject>(), static_cast<jlong>( chat_id ), QJniObject::fromString( newest.conversationTitle ).object<jstring>(),
    static_cast<jboolean>( newest.isGroupChat ), senders_array.arrayObject(), texts_array.arrayObject(), sent_at_array.arrayObject(),
    QJniObject::fromString( newest.messageUuid.toString( QUuid::WithoutBraces ) ).object<jstring>(), static_cast<jint>( number ),
    static_cast<jboolean>( silent ) );
}

void AndroidNotificationShade::cancelChat( VNumber chat_id )
{
  QJniObject::callStaticMethod<void>( c_notificationsClass, "cancelChat", "(Landroid/content/Context;J)V", context().object<jobject>(),
                                      static_cast<jlong>( chat_id ) );
}

void AndroidNotificationShade::postSummary( const QString& text )
{
  QJniObject::callStaticMethod<void>( c_notificationsClass, "postSummary", "(Landroid/content/Context;Ljava/lang/String;)V",
                                      context().object<jobject>(), QJniObject::fromString( text ).object<jstring>() );
}

void AndroidNotificationShade::cancelSummary()
{
  QJniObject::callStaticMethod<void>( c_notificationsClass, "cancelSummary", "(Landroid/content/Context;)V", context().object<jobject>() );
}

void AndroidNotificationShade::postNotice( const QUuid& notice_id, const QString& title, const QString& text, VNumber chat_id, bool is_ring )
{
  QJniObject::callStaticMethod<void>(
    c_notificationsClass, "postNotice", "(Landroid/content/Context;Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;JZ)V",
    context().object<jobject>(), QJniObject::fromString( notice_id.toString( QUuid::WithoutBraces ) ).object<jstring>(),
    QJniObject::fromString( title ).object<jstring>(), QJniObject::fromString( text ).object<jstring>(), static_cast<jlong>( chat_id ),
    static_cast<jboolean>( is_ring ) );
}

void AndroidNotificationShade::cancelNotice( const QUuid& notice_id )
{
  QJniObject::callStaticMethod<void>( c_notificationsClass, "cancelNotice", "(Landroid/content/Context;Ljava/lang/String;)V",
                                      context().object<jobject>(),
                                      QJniObject::fromString( notice_id.toString( QUuid::WithoutBraces ) ).object<jstring>() );
}

void AndroidNotificationShade::cancelAll()
{
  QJniObject::callStaticMethod<void>( c_notificationsClass, "cancelAll", "(Landroid/content/Context;)V", context().object<jobject>() );
  qCDebug( lcUi ) << qPrintable( objectName() ) << "took back every notification";
}
