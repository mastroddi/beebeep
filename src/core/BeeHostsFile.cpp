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

#include "BeeHostsFile.h"
#include "NetworkDefaults.h"
#include "Log.h"
#include "LogText.h"

#include <QFile>
#include <QHostAddress>
#include <QTextStream>

#include <algorithm>

namespace
{
constexpr auto c_blockedLinePrefix = '!';

/** @brief One line of the file that is neither blank nor a comment. */
struct Entry
{
  int lineNumber;
  QString text;
};

/**
 * @brief Every line of file_path that is neither blank nor a comment, trimmed, with its line number.
 *
 * A missing (or unreadable) file is an empty list -- "no policy
 * configured", not a failure.
 */
QList<Entry> readEntries( const QString& file_path )
{
  QList<Entry> entries;

  QFile file( file_path );
  if( !file.open( QIODevice::ReadOnly | QIODevice::Text ) )
    return entries;

  QTextStream stream( &file );
  int line_number = 0;
  while( !stream.atEnd() )
  {
    ++line_number;
    const QString line = stream.readLine().trimmed();
    if( line.isEmpty() )
      continue;

    const QChar first_char = line.at( 0 );
    if( first_char == QLatin1Char( '#' ) || first_char == QLatin1Char( '*' ) || first_char == QLatin1Char( '/' ) )
      continue; // comment, same convention as the legacy codebase's own beehosts.ini

    entries.append( Entry{ line_number, line } );
  }
  return entries;
}

/** @brief The widest prefix that still holds an address besides its network and broadcast ones: a /30. */
constexpr int c_maxSubnetPrefixLength = 30;
/** @brief The legacy spelling's prefix: `a.b.c.255` is the /24 it ends. */
constexpr int c_legacySubnetPrefixLength = 24;

/** @brief The address part of host, without a trailing `:port` when host is an IPv4 form. */
QString withoutIPv4Port( const QString& host )
{
  const qsizetype colon = host.lastIndexOf( QLatin1Char( ':' ) );
  return colon > 0 && host.count( QLatin1Char( ':' ) ) == 1 ? host.left( colon ) : host;
}

/** @brief True for a line that names a whole subnet: `10.0.5.0/24`, or the legacy `10.0.5.255` (a port after either too, to be refused). */
bool namesSubnet( const QString& host )
{
  if( host.contains( QLatin1Char( '/' ) ) )
    return true;
  const QHostAddress address( withoutIPv4Port( host ) );
  return address.protocol() == QAbstractSocket::IPv4Protocol && ( address.toIPv4Address() & 0xFF ) == 0xFF;
}

/**
 * @brief Reads a subnet line's first word into host (Way::Subnet), or says why not.
 * @return An empty string when host is filled in; otherwise the reason, for the warning.
 */
QString parseSubnet( const QString& given_text, HostToContact& host )
{
  // 5.x wrote its own lines as `a.b.c.255:36475` (an import copies them): the discovery port named is no other port.
  QString text = given_text;
  if( !text.contains( QLatin1Char( '/' ) ) && withoutIPv4Port( text ) != text
      && text.section( QLatin1Char( ':' ), 1 ) == QString::number( NetworkDefaults::c_broadcastPort ) )
    text = withoutIPv4Port( text );
  if( text.contains( QLatin1Char( ']' ) ) || ( text.contains( QLatin1Char( '/' ) ) && text.section( QLatin1Char( '/' ), 1 ).contains( QLatin1Char( ':' ) ) )
      || ( !text.contains( QLatin1Char( '/' ) ) && withoutIPv4Port( text ) != text ) )
    return QStringLiteral( "gives a port other than %1, but a subnet line is always announced to on the discovery port" ).arg( NetworkDefaults::c_broadcastPort );

  QHostAddress address;
  int prefix_length = c_legacySubnetPrefixLength;
  if( text.contains( QLatin1Char( '/' ) ) )
  {
    const QPair<QHostAddress, int> subnet = QHostAddress::parseSubnet( text );
    address = subnet.first;
    prefix_length = subnet.second;
  }
  else
  {
    address = QHostAddress( text );
  }
  if( address.isNull() )
    return QStringLiteral( "is not a subnet (a.b.c.d/n, or a.b.c.255 for a /24)" );
  if( address.protocol() != QAbstractSocket::IPv4Protocol )
    return QStringLiteral( "names an IPv6 subnet, which is never announced to address by address" );
  if( prefix_length > c_maxSubnetPrefixLength )
    return QStringLiteral( "names a /31 or a /32, which holds no address to announce to -- write the host itself" );

  const quint32 mask = prefix_length == 0 ? 0u : ~0u << ( 32 - prefix_length );
  host.way = HostToContact::Way::Subnet;
  host.endpoint.host = QHostAddress( address.toIPv4Address() & mask ).toString();
  host.endpoint.port = 0;
  host.prefixLength = prefix_length;
  return QString();
}
} // namespace

namespace BeeHostsFile
{

QList<NetworkAddress> parseBlockedAddresses( const QString& file_path )
{
  return parseBlockedAddresses( QStringList{ file_path } );
}

QList<NetworkAddress> parseBlockedAddresses( const QStringList& file_paths )
{
  QList<NetworkAddress> blocked_addresses;

  for( const QString& file_path : file_paths )
  {
    for( const Entry& entry : readEntries( file_path ) )
    {
      if( entry.text.at( 0 ) != QLatin1Char( c_blockedLinePrefix ) )
        continue; // a host to contact: parseHostsToContact()'s

      NetworkAddress parsed_address;
      if( !parsed_address.fromString( entry.text.mid( 1 ).trimmed() ) )
      {
        qCWarning( lcApp ) << "beehosts.ini" << qPrintable( LogText::ownPath( file_path ) ) << "line" << entry.lineNumber
                            << "could not be parsed as a host address (a block names an address, never a host name) -- ignoring";
        continue;
      }

      // Host-only, deliberately: unlike --block-address/the console's
      // block_address (test-oriented, where narrowing to one port matters
      // for several instances sharing one host), a real user's beehosts.ini
      // entry means "block this peer", full stop -- a stray ":port" is
      // dropped rather than silently narrowing the block to just that one
      // port and leaving the peer free on every other one.
      if( parsed_address.isHostPortValid() )
      {
        qCWarning( lcApp ) << "beehosts.ini" << qPrintable( LogText::ownPath( file_path ) ) << "line" << entry.lineNumber
                            << "gives a port, but beehosts.ini only blocks whole hosts -- ignoring the port";
      }

      blocked_addresses.append( NetworkAddress( parsed_address.hostAddress(), 0 ) );
    }
  }

  return blocked_addresses;
}

QList<HostToContact> parseHostsToContact( const QString& file_path )
{
  return parseHostsToContact( QStringList{ file_path } );
}

QList<HostToContact> parseHostsToContact( const QStringList& file_paths )
{
  QList<HostToContact> hosts;

  for( const QString& file_path : file_paths )
  {
    for( const Entry& entry : readEntries( file_path ) )
    {
      if( entry.text.at( 0 ) == QLatin1Char( c_blockedLinePrefix ) )
        continue; // a block: parseBlockedAddresses()'s

      const QStringList words = entry.text.simplified().split( QLatin1Char( ' ' ) );
      if( words.size() > 2 )
      {
        qCWarning( lcApp ) << "beehosts.ini" << qPrintable( LogText::ownPath( file_path ) ) << "line" << entry.lineNumber
                            << "says more than \"host[:port] [udp|tcp]\" -- ignoring";
        continue;
      }

      HostToContact host;
      if( words.size() == 2 )
      {
        const QString way = words.at( 1 ).toLower();
        if( way == QLatin1String( "tcp" ) )
          host.way = HostToContact::Way::Dial;
        else if( way != QLatin1String( "udp" ) )
        {
          qCWarning( lcApp ) << "beehosts.ini" << qPrintable( LogText::ownPath( file_path ) ) << "line" << entry.lineNumber
                              << "ends with" << words.at( 1 ) << "-- the way is udp or tcp; ignoring the line";
          continue;
        }
      }

      if( namesSubnet( words.at( 0 ) ) )
      {
        if( host.way == HostToContact::Way::Dial )
        {
          qCWarning( lcApp ) << "beehosts.ini" << qPrintable( LogText::ownPath( file_path ) ) << "line" << entry.lineNumber
                              << "names a subnet with tcp, but a subnet is only ever announced to, never dialed -- ignoring";
          continue;
        }
        const QString refusal = parseSubnet( words.at( 0 ), host );
        if( !refusal.isEmpty() )
        {
          qCWarning( lcApp ) << "beehosts.ini" << qPrintable( LogText::ownPath( file_path ) ) << "line" << entry.lineNumber << qPrintable( refusal ) << "-- ignoring";
          continue;
        }
        const bool subnet_listed = std::ranges::any_of( hosts, [ &host ]( const HostToContact& listed )
        {
          return listed.way == HostToContact::Way::Subnet && listed.prefixLength == host.prefixLength && listed.endpoint.host == host.endpoint.host;
        } );
        if( !subnet_listed )
          hosts.append( host );
        continue;
      }

      bool parsed = false;
      host.endpoint = HostEndpoint::fromString( words.at( 0 ), &parsed );
      if( !parsed )
      {
        qCWarning( lcApp ) << "beehosts.ini" << qPrintable( LogText::ownPath( file_path ) ) << "line" << entry.lineNumber
                            << "is neither an address nor a host name -- ignoring";
        continue;
      }

      const bool already_listed = std::ranges::any_of( hosts, [ &host ]( const HostToContact& listed )
      {
        return listed.way == host.way && listed.endpoint.port == host.endpoint.port
            && listed.endpoint.host.compare( host.endpoint.host, Qt::CaseInsensitive ) == 0;
      } );
      if( !already_listed )
        hosts.append( host );
    }
  }

  return hosts;
}

} // namespace BeeHostsFile
