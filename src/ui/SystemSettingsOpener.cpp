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

#include "SystemSettingsOpener.h"
#include "Log.h"

#if defined( Q_OS_ANDROID )
#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#elif defined( Q_OS_IOS ) || defined( Q_OS_MACOS )
#include <QDesktopServices>
#include <QUrl>
#endif

namespace
{
#if defined( Q_OS_ANDROID )
  constexpr jint c_flagActivityNewTask = 0x10000000; // Intent.FLAG_ACTIVITY_NEW_TASK

  enum class Target { System, PackageUri, PackageExtra };

  /** An Intent for action: on the app's own package as its data (PackageUri) or as the extra the notification settings read (PackageExtra). */
  bool startSettingsActivity( const char* action, Target target )
  {
    const QJniObject context = QNativeInterface::QAndroidApplication::context();
    const QJniObject package_name = context.callObjectMethod( "getPackageName", "()Ljava/lang/String;" );
    QJniObject intent;
    if( target == Target::PackageUri )
    {
      const QJniObject uri = QJniObject::callStaticObjectMethod( "android/net/Uri", "fromParts",
                                                                 "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)Landroid/net/Uri;",
                                                                 QJniObject::fromString( QStringLiteral( "package" ) ).object<jstring>(),
                                                                 package_name.object<jstring>(), nullptr );
      intent = QJniObject( "android/content/Intent", "(Ljava/lang/String;Landroid/net/Uri;)V",
                           QJniObject::fromString( QString::fromLatin1( action ) ).object<jstring>(), uri.object() );
    }
    else
    {
      intent = QJniObject( "android/content/Intent", "(Ljava/lang/String;)V", QJniObject::fromString( QString::fromLatin1( action ) ).object<jstring>() );
    }
    if( target == Target::PackageExtra )
      intent.callObjectMethod( "putExtra", "(Ljava/lang/String;Ljava/lang/String;)Landroid/content/Intent;",
                               QJniObject::fromString( QStringLiteral( "android.provider.extra.APP_PACKAGE" ) ).object<jstring>(),
                               package_name.object<jstring>() );
    if( !intent.isValid() )
      return false;
    // Through the environment, not QJniObject: a maker's system without the page throws
    // ActivityNotFoundException, which QJniObject would clear unseen.
    QJniEnvironment env;
    // **Deliberately in BeeBEEP's own task when an activity opens it**: with a
    // new task Android places the page by its affinity, in Settings' task, and
    // Back or the page's OK returns to whatever Settings showed before. A
    // service context has no task to share and must ask for a new one.
    jclass activity_class = env->FindClass( "android/app/Activity" );
    const bool from_activity = activity_class && env->IsInstanceOf( context.object(), activity_class );
    if( activity_class )
      env->DeleteLocalRef( activity_class );
    env.checkAndClearExceptions();
    if( !from_activity )
      intent.callObjectMethod( "addFlags", "(I)Landroid/content/Intent;", c_flagActivityNewTask );
    qCDebug( lcUi ) << "SystemSettingsOpener" << action << ( from_activity ? "opens in BeeBEEP's task" : "opens in a new task, from a service" );
    jclass context_class = env->GetObjectClass( context.object() );
    const jmethodID start_activity = env->GetMethodID( context_class, "startActivity", "(Landroid/content/Intent;)V" );
    env->DeleteLocalRef( context_class );
    if( !start_activity )
    {
      env.checkAndClearExceptions();
      return false;
    }
    env->CallVoidMethod( context.object(), start_activity, intent.object() );
    return !env.checkAndClearExceptions();
  }
#endif
}

bool SystemSettingsOpener::canOpen( Page page ) noexcept
{
#if defined( Q_OS_ANDROID )
  return page == Page::AppPermissions || page == Page::Location || page == Page::Notifications || page == Page::BatteryExemption
         || page == Page::BluetoothEnable;
#elif defined( Q_OS_MACOS )
  return page == Page::AppPermissions || page == Page::LocalNetwork;
#elif defined( Q_OS_IOS )
  return page == Page::AppPermissions;
#else
  Q_UNUSED( page );
  return false;
#endif
}

bool SystemSettingsOpener::open( Page page )
{
  if( !canOpen( page ) )
    return false;
  bool opened = false;
#if defined( Q_OS_ANDROID )
  switch( page )
  {
  case Page::Location: opened = startSettingsActivity( "android.settings.LOCATION_SOURCE_SETTINGS", Target::System ); break;
  case Page::Notifications: opened = startSettingsActivity( "android.settings.APP_NOTIFICATION_SETTINGS", Target::PackageExtra ); break;
  case Page::BatteryExemption: opened = startSettingsActivity( "android.settings.REQUEST_IGNORE_BATTERY_OPTIMIZATIONS", Target::PackageUri ); break;
  case Page::BluetoothEnable: opened = startSettingsActivity( "android.bluetooth.adapter.action.REQUEST_ENABLE", Target::System ); break;
  default: opened = startSettingsActivity( "android.settings.APPLICATION_DETAILS_SETTINGS", Target::PackageUri ); break;
  }
#elif defined( Q_OS_IOS )
  opened = QDesktopServices::openUrl( QUrl( QStringLiteral( "app-settings:" ) ) ); // UIApplicationOpenSettingsURLString
#elif defined( Q_OS_MACOS )
  const QString pane = page == Page::LocalNetwork ? QStringLiteral( "Privacy_LocalNetwork" ) : QStringLiteral( "Privacy_Bluetooth" );
  opened = QDesktopServices::openUrl( QUrl( QStringLiteral( "x-apple.systempreferences:com.apple.preference.security?" ) + pane ) );
#endif
  qCDebug( lcUi ) << "SystemSettingsOpener" << ( opened ? "opened" : "could not open" ) << "the system's page" << static_cast<int>( page );
  return opened;
}
