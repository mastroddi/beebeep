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


#include "NotificationPermission.h"
#include "Log.h"
#include "SystemSettingsOpener.h"

#include <QSettings>

#if defined( Q_OS_ANDROID )
#include <QCoreApplication>
#include <QJniObject>
#endif

namespace
{
#if defined( Q_OS_MACOS )
const char* const c_askedKey = "Apple/NotificationsPermissionAsked";
#else
const char* const c_askedKey = "Android/NotificationsPermissionAsked";
#endif

#if defined( Q_OS_ANDROID )
constexpr const char* c_notificationsClass = "net/beebeep/beebeep/BeeNotifications";

NotificationPermission::Status androidNotificationsStatus()
{
  const bool enabled = QJniObject::callStaticMethod<jboolean>( c_notificationsClass, "areEnabled", "(Landroid/content/Context;)Z",
                                                               QNativeInterface::QAndroidApplication::context().object<jobject>() );
  // Android cannot tell "never asked" from "refused": its own question decides whether it shows.
  return enabled ? NotificationPermission::Status::Allowed : NotificationPermission::Status::NotDetermined;
}

void androidAskForNotifications()
{
  QJniObject::callStaticMethod<void>( c_notificationsClass, "requestPermission", "(Landroid/content/Context;)V",
                                      QNativeInterface::QAndroidApplication::context().object<jobject>() );
}
#endif
} // anonymous namespace

NotificationPermission::NotificationPermission( QSettings& settings, bool available, QObject* parent )
 : QObject( parent ),
   m_settings( settings ),
   m_available( available ),
   m_asked( settings.value( QLatin1String( c_askedKey ), false ).toBool() ),
#if defined( Q_OS_ANDROID )
   m_status( &androidNotificationsStatus ),
   m_request( &androidAskForNotifications ),
#else
   m_status( []() { return Status::Allowed; } ),
   m_request( []() {} ),
#endif
   m_openSettings( []() { return SystemSettingsOpener::open( SystemSettingsOpener::Page::Notifications ); } )
{
  setObjectName( QStringLiteral( "NotificationPermission" ) );
  refresh();
}

void NotificationPermission::setSystem( StatusFunction status, RequestFunction request, OpenSettingsFunction open_settings )
{
  m_status = std::move( status );
  m_request = std::move( request );
  m_openSettings = std::move( open_settings );
  refresh();
}

bool NotificationPermission::isAvailable() const noexcept
{
  return m_available;
}

bool NotificationPermission::isRefused() const noexcept
{
  return m_refused;
}

bool NotificationPermission::askOnce()
{
  if( !m_available || m_asked )
    return false;
  m_asked = true;
  m_settings.setValue( QLatin1String( c_askedKey ), true ); // before the question: a restart in the middle of it never asks again
  const Status status = m_status();
  if( status == Status::Allowed )
  {
    qCDebug( lcUi ) << qPrintable( objectName() ) << "notifications already allowed: nothing to ask";
    return false;
  }
  if( status == Status::Denied )
  {
    // The system shows no question to an app it refused already: waiting for an answer would hold every later question.
    qCDebug( lcUi ) << qPrintable( objectName() ) << "notifications already refused: no question, said in Settings";
    refresh();
    return false;
  }
  qCDebug( lcUi ) << qPrintable( objectName() ) << "asks the system to allow notifications, once";
  m_request();
  return true;
}

void NotificationPermission::refresh()
{
  const bool refused = m_available && m_asked && m_status() != Status::Allowed;
  if( refused == m_refused )
    return;
  m_refused = refused;
  qCDebug( lcUi ) << qPrintable( objectName() ) << ( refused ? "notifications are off for BeeBEEP" : "notifications are allowed again" );
  emit refusedChanged();
}

void NotificationPermission::openSettings()
{
  if( !m_openSettings() )
    qCWarning( lcUi ) << qPrintable( objectName() ) << "could not open the system's notification settings";
}
