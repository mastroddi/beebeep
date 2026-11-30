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

#include "InterfaceVerdictLog.h"

#include "NetworkInterfaceFilter.h"

#include <QDebug>
#include <QSet>

namespace
{
/** One interface's facts and verdict, as the log tells them. */
QString describe( const QNetworkInterface& network_interface )
{
  bool has_broadcast = false;
  const QList<QNetworkAddressEntry> entries = network_interface.addressEntries();
  for( const QNetworkAddressEntry& entry : entries )
    has_broadcast = has_broadcast || !entry.broadcast().isNull();
  const QString human_readable_name = network_interface.humanReadableName();
  const char* refusal = NetworkInterfaceFilter::refusal( network_interface.name(), network_interface.flags(), network_interface.type(), human_readable_name );
  QString line;
  QDebug debug( &line );
  debug.nospace() << "interface " << network_interface.name();
  if( !human_readable_name.isEmpty() && human_readable_name != network_interface.name() )
    debug << " \"" << qPrintable( human_readable_name ) << "\"";
  debug << " (type " << network_interface.type() << ", flags "
                            << network_interface.flags() << ", " << ( has_broadcast ? "broadcast" : "no broadcast" ) << "): "
                            << ( refusal ? QStringLiteral( "refused, %1" ).arg( QLatin1String( refusal ) ) : QStringLiteral( "accepted" ) );
  return line;
}
}

QStringList InterfaceVerdictLog::note( const QList<QNetworkInterface>& network_interfaces )
{
  QStringList lines;
  QSet<QString> seen;
  for( const QNetworkInterface& network_interface : network_interfaces )
  {
    const QString name = network_interface.name();
    seen.insert( name );
    const QString line = describe( network_interface );
    auto last = m_lastLines.find( name );
    if( last != m_lastLines.end() && last.value() == line )
      continue;
    lines.append( line );
    m_lastLines.insert( name, line );
  }
  for( auto it = m_lastLines.begin(); it != m_lastLines.end(); )
  {
    if( seen.contains( it.key() ) )
    {
      ++it;
      continue;
    }
    lines.append( QStringLiteral( "interface %1: gone" ).arg( it.key() ) );
    it = m_lastLines.erase( it );
  }
  return lines;
}
