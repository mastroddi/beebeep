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

#include "LinuxProcNetParser.h"

#include <QList>
#include <QtEndian>

namespace
{

constexpr uint c_routeFlagUp = 0x0001;      // RTF_UP
constexpr uint c_routeFlagGateway = 0x0002; // RTF_GATEWAY
constexpr uint c_arpFlagComplete = 0x02;    // ATF_COM

/** Splits a /proc/net table into its data rows' whitespace-separated fields, header line dropped. */
QList<QList<QByteArray>> tableRows( const QByteArray& table )
{
  QList<QList<QByteArray>> rows;
  const QList<QByteArray> lines = table.split( '\n' );
  for( qsizetype i = 1; i < lines.size(); ++i )
  {
    const QByteArray line = lines.at( i ).simplified();
    if( !line.isEmpty() )
      rows.append( line.split( ' ' ) );
  }
  return rows;
}

}

namespace LinuxProcNetParser
{

QHash<QString, QHostAddress> defaultGateways( const QByteArray& proc_net_route )
{
  QHash<QString, QHostAddress> gateways;
  const QList<QList<QByteArray>> rows = tableRows( proc_net_route );
  for( const QList<QByteArray>& fields : rows )
  {
    // Iface Destination Gateway Flags RefCnt Use Metric Mask MTU Window IRTT
    if( fields.size() < 8 )
      continue;

    bool destination_ok = false;
    bool gateway_ok = false;
    bool flags_ok = false;
    bool mask_ok = false;
    const uint destination = fields.at( 1 ).toUInt( &destination_ok, 16 );
    const uint gateway = fields.at( 2 ).toUInt( &gateway_ok, 16 );
    const uint flags = fields.at( 3 ).toUInt( &flags_ok, 16 );
    const uint mask = fields.at( 7 ).toUInt( &mask_ok, 16 );
    if( !destination_ok || !gateway_ok || !flags_ok || !mask_ok )
      continue;

    if( destination != 0 || mask != 0 || ( flags & ( c_routeFlagUp | c_routeFlagGateway ) ) != ( c_routeFlagUp | c_routeFlagGateway ) || gateway == 0 )
      continue;

    const QString interface_name = QString::fromLatin1( fields.at( 0 ) );
    if( gateways.contains( interface_name ) )
      continue;

    // The kernel prints the in_addr's s_addr as a native-endian integer, and
    // s_addr holds network (big-endian) byte order.
    gateways.insert( interface_name, QHostAddress( qFromBigEndian<quint32>( static_cast<quint32>( gateway ) ) ) );
  }
  return gateways;
}

QString arpHardwareAddress( const QByteArray& proc_net_arp, const QHostAddress& ip, const QString& device )
{
  const QByteArray ip_text = ip.toString().toLatin1();
  const QByteArray device_text = device.toLatin1();
  const QList<QList<QByteArray>> rows = tableRows( proc_net_arp );
  for( const QList<QByteArray>& fields : rows )
  {
    // IP-address HW-type Flags HW-address Mask Device
    if( fields.size() < 6 || fields.at( 0 ) != ip_text || fields.at( 5 ) != device_text )
      continue;

    bool flags_ok = false;
    const uint flags = fields.at( 2 ).toUInt( &flags_ok, 16 );
    if( !flags_ok || !( flags & c_arpFlagComplete ) || fields.at( 3 ) == "00:00:00:00:00:00" )
      return QString();

    return QString::fromLatin1( fields.at( 3 ) ).toLower();
  }
  return QString();
}

} // namespace LinuxProcNetParser
