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
#include "Log.h"
#include "LogText.h"

#include <QFile>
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

      QString refusal;
      const HostToContact host = HostToContact::fromLine( entry.text, &refusal );
      if( !refusal.isEmpty() )
      {
        qCWarning( lcApp ) << "beehosts.ini" << qPrintable( LogText::ownPath( file_path ) ) << "line" << entry.lineNumber << qPrintable( refusal ) << "-- ignoring";
        continue;
      }
      if( !std::ranges::any_of( hosts, [ &host ]( const HostToContact& listed ) { return listed.isSameAs( host ); } ) )
        hosts.append( host );
    }
  }

  return hosts;
}

} // namespace BeeHostsFile
