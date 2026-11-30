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

#include "FreedesktopQuietProbe.h"
#include "GioSettingsReader.h"
#include "Log.h"

#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

namespace
{
const QString c_daemonService = QStringLiteral( "org.freedesktop.Notifications" );
const QString c_daemonPath = QStringLiteral( "/org/freedesktop/Notifications" );
const QString c_daemonInterface = QStringLiteral( "org.freedesktop.Notifications" );
const QString c_propertiesInterface = QStringLiteral( "org.freedesktop.DBus.Properties" );
const QString c_inhibitedProperty = QStringLiteral( "Inhibited" );

const QString c_xfconfService = QStringLiteral( "org.xfce.Xfconf" );
const QString c_xfconfPath = QStringLiteral( "/org/xfce/Xfconf" );
const QString c_xfconfInterface = QStringLiteral( "org.xfce.Xfconf" );
const QString c_xfconfChannel = QStringLiteral( "xfce4-notifyd" );
const QString c_xfconfDoNotDisturb = QStringLiteral( "/do-not-disturb" );

const QString c_gnomeNotificationSchema = QStringLiteral( "org.gnome.desktop.notifications" );
const QString c_gnomeShowBannersKey = QStringLiteral( "show-banners" );

/** @brief Whether desktop is one of current_desktop's colon-separated names, ignoring case. */
bool isDesktop( const QString& current_desktop, const QString& desktop )
{
  return current_desktop.split( QLatin1Char( ':' ), Qt::SkipEmptyParts ).contains( desktop, Qt::CaseInsensitive );
}
}

FreedesktopQuietProbe::FreedesktopQuietProbe( const QDBusConnection& bus, const QString& current_desktop, QObject* parent )
 : QObject( parent ),
   m_bus( bus )
{
  setObjectName( QStringLiteral( "FreedesktopQuietProbe" ) );

  if( isDesktop( current_desktop, QStringLiteral( "GNOME" ) ) )
  {
    mp_gnomeNotificationSettings = std::make_unique<GioSettingsReader>( c_gnomeNotificationSchema, c_gnomeShowBannersKey );
    if( !mp_gnomeNotificationSettings->isValid() )
      qCDebug( lcUi ) << qPrintable( objectName() ) << "cannot read GNOME's" << c_gnomeShowBannersKey << "-- its do-not-disturb is not followed";
  }

  if( !m_bus.isConnected() )
    return;

  followDaemon();
  if( isDesktop( current_desktop, QStringLiteral( "XFCE" ) ) )
    followXfconf();
}

FreedesktopQuietProbe::~FreedesktopQuietProbe() = default;

bool FreedesktopQuietProbe::isQuiet()
{
  if( m_daemonInhibited || m_xfceDoNotDisturb )
    return true;
  return mp_gnomeNotificationSettings && !mp_gnomeNotificationSettings->boolValue( true );
}

void FreedesktopQuietProbe::onDaemonPropertiesChanged( const QString& interface_name, const QVariantMap& changed_properties, const QStringList& invalidated_properties )
{
  Q_UNUSED( invalidated_properties ) // Inhibited always comes with its value
  if( interface_name != c_daemonInterface || !changed_properties.contains( c_inhibitedProperty ) )
    return;

  m_daemonInhibited = changed_properties.value( c_inhibitedProperty ).toBool();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "hears the notification daemon inhibited:" << m_daemonInhibited;
}

void FreedesktopQuietProbe::onXfconfPropertyChanged( const QString& channel, const QString& property, const QDBusVariant& value )
{
  if( channel != c_xfconfChannel || property != c_xfconfDoNotDisturb )
    return;

  m_xfceDoNotDisturb = value.variant().toBool();
  qCDebug( lcUi ) << qPrintable( objectName() ) << "hears Xfce's do-not-disturb:" << m_xfceDoNotDisturb;
}

void FreedesktopQuietProbe::onXfconfPropertyRemoved( const QString& channel, const QString& property )
{
  if( channel == c_xfconfChannel && property == c_xfconfDoNotDisturb )
    m_xfceDoNotDisturb = false;
}

void FreedesktopQuietProbe::followDaemon()
{
  m_bus.connect( c_daemonService, c_daemonPath, c_propertiesInterface, QStringLiteral( "PropertiesChanged" ),
                 this, SLOT( onDaemonPropertiesChanged( QString, QVariantMap, QStringList ) ) );

  QDBusMessage call = QDBusMessage::createMethodCall( c_daemonService, c_daemonPath, c_propertiesInterface, QStringLiteral( "Get" ) );
  call << c_daemonInterface << c_inhibitedProperty;
  call.setAutoStartService( false );
  auto* watcher = new QDBusPendingCallWatcher( m_bus.asyncCall( call ), this );
  connect( watcher, &QDBusPendingCallWatcher::finished, this, [ this ]( QDBusPendingCallWatcher* finished_call )
  {
    const QDBusPendingReply<QDBusVariant> reply = *finished_call;
    finished_call->deleteLater();
    if( reply.isError() )
      return; // a daemon without the property (most of them): nothing to follow
    m_daemonInhibited = reply.value().variant().toBool();
    qCDebug( lcUi ) << qPrintable( objectName() ) << "reads the notification daemon inhibited:" << m_daemonInhibited;
  } );
}

void FreedesktopQuietProbe::followXfconf()
{
  m_bus.connect( c_xfconfService, c_xfconfPath, c_xfconfInterface, QStringLiteral( "PropertyChanged" ),
                 this, SLOT( onXfconfPropertyChanged( QString, QString, QDBusVariant ) ) );
  m_bus.connect( c_xfconfService, c_xfconfPath, c_xfconfInterface, QStringLiteral( "PropertyRemoved" ),
                 this, SLOT( onXfconfPropertyRemoved( QString, QString ) ) );

  QDBusMessage call = QDBusMessage::createMethodCall( c_xfconfService, c_xfconfPath, c_xfconfInterface, QStringLiteral( "GetProperty" ) );
  call << c_xfconfChannel << c_xfconfDoNotDisturb;
  call.setAutoStartService( false );
  auto* watcher = new QDBusPendingCallWatcher( m_bus.asyncCall( call ), this );
  connect( watcher, &QDBusPendingCallWatcher::finished, this, [ this ]( QDBusPendingCallWatcher* finished_call )
  {
    const QDBusPendingReply<QDBusVariant> reply = *finished_call;
    finished_call->deleteLater();
    if( reply.isError() )
      return; // never turned on yet: the property does not exist
    m_xfceDoNotDisturb = reply.value().variant().toBool();
    qCDebug( lcUi ) << qPrintable( objectName() ) << "reads Xfce's do-not-disturb:" << m_xfceDoNotDisturb;
  } );
}
