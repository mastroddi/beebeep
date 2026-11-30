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

#include "RouterHardwareAddress.h"
#include "NetworkFingerprint.h"

#include <QStringList>

namespace
{

constexpr int c_macOctets = 6;
constexpr char c_signatureRouterField[] = "IPv4.Router=";

/** The router a state names: its Router, else the IPv4.Router field of its NetworkSignature ("IPv4.Router=a.b.c.d;..."). */
QString routerOf( const QVariantMap& state )
{
  const QString router = state.value( QLatin1String( RouterHardwareAddress::c_routerKey ) ).toString();
  if( !router.isEmpty() )
    return router;
  const QStringList fields = state.value( QLatin1String( RouterHardwareAddress::c_networkSignatureKey ) ).toString().split( QLatin1Char( ';' ) );
  for( const QString& field : fields )
  {
    if( field.startsWith( QLatin1String( c_signatureRouterField ) ) )
      return field.mid( static_cast<qsizetype>( sizeof( c_signatureRouterField ) - 1 ) );
  }
  return QString();
}

/** True if text is six octets of one or two hex digits joined by ':'. */
bool isMacAddress( const QString& text )
{
  const QStringList octets = text.split( QLatin1Char( ':' ) );
  if( octets.size() != c_macOctets )
    return false;
  for( const QString& octet : octets )
  {
    if( octet.isEmpty() || octet.size() > 2 )
      return false;
    bool ok = false;
    octet.toUInt( &ok, 16 );
    if( !ok )
      return false;
  }
  return true;
}

/** True if text names the IPv4 address gateway. */
bool isGateway( const QString& text, const QHostAddress& gateway )
{
  const QHostAddress address( text );
  return !address.isNull() && address.protocol() == QAbstractSocket::IPv4Protocol && address.isEqual( gateway, QHostAddress::StrictConversion );
}

}

namespace RouterHardwareAddress
{

QString fromServiceStates( const QList<QVariantMap>& ipv4_states, const QString& interface_name, const QHostAddress& gateway )
{
  if( interface_name.isEmpty() || gateway.protocol() != QAbstractSocket::IPv4Protocol )
    return QString();

  for( const QVariantMap& state : ipv4_states )
  {
    if( state.value( QLatin1String( c_interfaceNameKey ) ).toString() != interface_name || !isGateway( routerOf( state ), gateway ) )
      continue;
    const QVariant resolved_address = state.value( QLatin1String( c_resolvedAddressKey ) );
    if( resolved_address.isValid() && !isGateway( resolved_address.toString(), gateway ) )
      continue;
    const QString mac = state.value( QLatin1String( c_resolvedHardwareAddressKey ) ).toString().trimmed();
    if( isMacAddress( mac ) )
      return NetworkFingerprint::normalizedHardwareAddress( mac );
  }
  return QString();
}

} // namespace RouterHardwareAddress
