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

#include "LocalNetworkProbe.h"
#include "NetworkFingerprint.h"

#include <QCoreApplication>
#include <QJniEnvironment>
#include <QJniObject>
#include <QNetworkInterface>

namespace
{

/** @brief The Wi-Fi now from BeeWifiName.current(): { name, gateway, subnet }, each empty when unknown; empty for no Wi-Fi. */
QStringList currentWifi()
{
  const QJniObject context = QNativeInterface::QAndroidApplication::context();
  if( !context.isValid() )
    return QStringList();
  const QJniObject result = QJniObject::callStaticObjectMethod( "net/beebeep/beebeep/BeeWifiName", "current",
                                                                "(Landroid/content/Context;)[Ljava/lang/String;", context.object() );
  if( !result.isValid() )
    return QStringList();
  QJniEnvironment env;
  const auto array = static_cast<jobjectArray>( result.object() );
  QStringList fields;
  for( jsize index = 0; index < env->GetArrayLength( array ); ++index )
  {
    const QJniObject field = QJniObject::fromLocalRef( env->GetObjectArrayElement( array, index ) );
    fields.append( field.toString() );
  }
  return fields.size() == 3 ? fields : QStringList();
}

}

QList<JoinedNetwork> LocalNetworkProbe::joinedNetworks()
{
  // Only the Wi-Fi: mobile data is no network BeeBEEP meets anyone on. Its gateway's MAC cannot be read on Android, its
  // name can, with the precise location permission and the location setting on; without the name the Wi-Fi is reported
  // unidentified, which counts as public and is never asked about.
  const QStringList wifi = currentWifi();
  if( wifi.isEmpty() )
    return QList<JoinedNetwork>();
  const QString& ssid = wifi.at( 0 );
  const QString& gateway = wifi.at( 1 );
  const QString& subnet = wifi.at( 2 );

  QList<JoinedNetwork> networks;
  const QList<QNetworkInterface> interfaces = QNetworkInterface::allInterfaces();
  for( const QNetworkInterface& network_interface : interfaces )
  {
    if( !NetworkFingerprint::isUsableInterface( network_interface ) )
      continue;
    JoinedNetwork network = NetworkFingerprint::subnetFallbackNetwork( network_interface );
    // The Wi-Fi's interface is the one on its subnet: Android names it as it likes (wlan0, swlan0).
    if( NetworkFingerprint::subnetText( NetworkFingerprint::preferredEntry( network_interface ) ) != subnet )
      continue;
    network.networkId = NetworkFingerprint::fromWifi( gateway, subnet, ssid );
    if( !ssid.isEmpty() )
      network.name = ssid;
    network.interfaceType = QNetworkInterface::Wifi;
    networks.append( network );
    break;
  }
  return networks;
}
