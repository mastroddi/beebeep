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


#include "PluginId.h"
#include "WindowsDeviceName.h"

#include <QRegularExpression>
#include <QStringList>

namespace PluginId
{

bool isValid( const QString& id )
{
  static const QRegularExpression component( QStringLiteral( "^[a-z][a-z0-9_-]{0,%1}$" ).arg( c_maxComponentChars - 1 ) );
  if( id.isEmpty() || id.size() > c_maxChars )
    return false;
  const QStringList components = id.split( QLatin1Char( '.' ) );
  if( components.size() < c_minComponents )
    return false;
  // The id is a folder's name: Windows reads "con.example.app" as its console, whatever follows the first dot.
  if( isReservedWindowsDeviceName( components.constFirst() ) )
    return false;
  for( const QString& part : components )
  {
    if( !component.match( part ).hasMatch() )
      return false;
  }
  return true;
}

bool isReserved( const QString& id )
{
  return id.startsWith( QLatin1String( c_reservedPrefix ) );
}

QString lastComponent( const QString& id )
{
  return id.section( QLatin1Char( '.' ), -1 );
}

} // namespace PluginId
