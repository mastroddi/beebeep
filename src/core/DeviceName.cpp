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

#include "DeviceName.h"
#include "TextRules.h"

#include <QHostAddress>
#include <QHostInfo>

namespace DeviceName
{

#ifndef Q_OS_ANDROID
QString detect()
{
#ifdef Q_OS_IOS
  return QString();
#else
  return fromHostName( QHostInfo::localHostName() );
#endif
}
#endif

QString fromHostName( const QString& host_name )
{
  const QString host = host_name.trimmed();
  if( !QHostAddress( host ).isNull() )
    return QString();
  const QString name = cleaned( host.section( QLatin1Char( '.' ), 0, 0 ) );
  return name.compare( QLatin1String( "localhost" ), Qt::CaseInsensitive ) == 0 ? QString() : name;
}

QString cleaned( const QString& name )
{
  return TextRules::cleanSingleLine( name, c_maxLength );
}

} // namespace DeviceName
