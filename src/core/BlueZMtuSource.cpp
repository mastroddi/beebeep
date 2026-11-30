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

#include "BlueZMtuSource.h"
#include "Log.h"

#include <QObject>
#include <QTimer>

#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#endif

namespace
{

const QString c_deviceInterface = QStringLiteral( "org.bluez.Device1" );
const QString c_characteristicInterface = QStringLiteral( "org.bluez.GattCharacteristic1" );

#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
constexpr int c_callTimeoutMsecs = 2000; // a local bus answers in milliseconds: this is only for a stuck bluetoothd
using DBusManagedObjects = QMap<QDBusObjectPath, BlueZMtuSource::Interfaces>;
#endif

} // anonymous namespace

BlueZMtuSource::BlueZMtuSource( const QBluetoothUuid& characteristic_uuid )
 : m_characteristicUuid( characteristic_uuid )
{
}

void BlueZMtuSource::requestMtu( const QString& device_key, QObject* context, std::function<void( int )> done )
{
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  static const QMetaType registered = qDBusRegisterMetaType<DBusManagedObjects>();
  Q_UNUSED( registered )

  const QDBusMessage call = QDBusMessage::createMethodCall( QStringLiteral( "org.bluez" ), QStringLiteral( "/" ),
                                                           QStringLiteral( "org.freedesktop.DBus.ObjectManager" ), QStringLiteral( "GetManagedObjects" ) );
  auto* watcher = new QDBusPendingCallWatcher( QDBusConnection::systemBus().asyncCall( call, c_callTimeoutMsecs ), context );
  const QBluetoothUuid characteristic_uuid = m_characteristicUuid;
  QObject::connect( watcher, &QDBusPendingCallWatcher::finished, context, [ watcher, device_key, characteristic_uuid, done ]()
  {
    watcher->deleteLater();
    const QDBusPendingReply<DBusManagedObjects> reply = *watcher;
    if( reply.isError() )
    {
      qCDebug( lcNetwork ) << "BlueZMtuSource: BlueZ's objects not read --" << reply.error().message() << "-- the link to" << qPrintable( device_key ) << "keeps Qt's MTU";
      done( -1 );
      return;
    }
    ManagedObjects objects;
    const DBusManagedObjects dbus_objects = reply.value();
    for( auto it = dbus_objects.cbegin(); it != dbus_objects.cend(); ++it )
      objects.insert( it.key().path(), it.value() );
    const int mtu = mtuOf( objects, device_key, characteristic_uuid );
    if( mtu < 0 )
      qCDebug( lcNetwork ) << "BlueZMtuSource: BlueZ names no MTU for the link to" << qPrintable( device_key ) << "-- it keeps Qt's MTU";
    done( mtu );
  } );
#else
  // No platform record to ask: answered a turn later all the same, as the interface promises.
  Q_UNUSED( device_key )
  QTimer::singleShot( 0, context, [ done ]() { done( -1 ); } );
#endif
}

int BlueZMtuSource::mtuOf( const ManagedObjects& objects, const QString& address, const QBluetoothUuid& characteristic_uuid )
{
  QString device_path;
  for( auto it = objects.cbegin(); it != objects.cend(); ++it )
  {
    const auto device = it.value().constFind( c_deviceInterface );
    if( device != it.value().cend() && device->value( QStringLiteral( "Address" ) ).toString().compare( address, Qt::CaseInsensitive ) == 0 )
    {
      device_path = it.key();
      break;
    }
  }
  if( device_path.isEmpty() )
    return -1;

  const QString prefix = device_path + QLatin1Char( '/' );
  for( auto it = objects.cbegin(); it != objects.cend(); ++it )
  {
    if( !it.key().startsWith( prefix ) )
      continue;
    const auto characteristic = it.value().constFind( c_characteristicInterface );
    if( characteristic == it.value().cend() || QBluetoothUuid( characteristic->value( QStringLiteral( "UUID" ) ).toString() ) != characteristic_uuid )
      continue;
    bool ok = false;
    const int mtu = characteristic->value( QStringLiteral( "MTU" ) ).toInt( &ok );
    return ok && mtu > 0 ? mtu : -1;
  }
  return -1;
}
