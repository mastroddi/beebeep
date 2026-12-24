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

#include "BlueZAdvertisements.h"

#include <QXmlStreamReader>

#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusObjectPath>
#endif

#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
namespace
{

const QString c_bluezService = QStringLiteral( "org.bluez" );
const QString c_advertisementsPath = QStringLiteral( "/qt/btle/advertisement" ); // Qt's own: the program's name and id under it, then each one
constexpr int c_callTimeoutMsecs = 1000; // a local bus answers in milliseconds: this is only for a stuck bluetoothd

QStringList childrenAt( const QString& service, const QString& path )
{
  const QDBusMessage call = QDBusMessage::createMethodCall( service, path, QStringLiteral( "org.freedesktop.DBus.Introspectable" ), QStringLiteral( "Introspect" ) );
  return BlueZAdvertisements::childrenOf( path, QDBusConnection::systemBus().call( call, QDBus::Block, c_callTimeoutMsecs ).arguments().value( 0 ).toString() );
}

} // anonymous namespace
#endif

QStringList BlueZAdvertisements::current()
{
  QStringList paths;
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  const QString ourselves = QDBusConnection::systemBus().baseService(); // answered inside this process
  if( ourselves.isEmpty() )
    return paths;
  const QStringList programs = childrenAt( ourselves, c_advertisementsPath );
  for( const QString& program : programs )
    paths += childrenAt( ourselves, program );
#endif
  return paths;
}

void BlueZAdvertisements::takeDown( const QStringList& paths )
{
#if defined( Q_OS_LINUX ) && !defined( Q_OS_ANDROID )
  if( paths.isEmpty() )
    return;
  const QStringList adapters = childrenAt( c_bluezService, QStringLiteral( "/org/bluez" ) );
  for( const QString& adapter : adapters )
  {
    for( const QString& path : paths )
    {
      QDBusMessage call = QDBusMessage::createMethodCall( c_bluezService, adapter, QStringLiteral( "org.bluez.LEAdvertisingManager1" ), QStringLiteral( "UnregisterAdvertisement" ) );
      call << QVariant::fromValue( QDBusObjectPath( path ) );
      QDBusConnection::systemBus().send( call );
    }
  }
#else
  Q_UNUSED( paths )
#endif
}

QStringList BlueZAdvertisements::childrenOf( const QString& path, const QString& introspection )
{
  QStringList children;
  QXmlStreamReader xml( introspection );
  if( !xml.readNextStartElement() || xml.name() != QLatin1String( "node" ) )
    return children;
  while( xml.readNextStartElement() )
  {
    const QString name = xml.attributes().value( QLatin1String( "name" ) ).toString();
    if( xml.name() == QLatin1String( "node" ) && !name.isEmpty() )
      children += path + QLatin1Char( '/' ) + name;
    xml.skipCurrentElement();
  }
  return children;
}
