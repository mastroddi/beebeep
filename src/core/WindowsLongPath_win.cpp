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

#include "WindowsLongPath.h"

#include <QDir>
#include <QFileInfo>

namespace
{

constexpr QLatin1StringView c_shareStart( "\\\\" );      /**< A share's path: \\host\share\... */
constexpr QLatin1StringView c_devicePrefix( "\\\\.\\" ); /**< A device's path: \\.\... */

} // anonymous namespace

QString WindowsLongPath::of( const QString& path )
{
  if( path.isEmpty() )
    return path;
  QString as_written = path;
  as_written.replace( QLatin1Char( '/' ), QLatin1Char( '\\' ) );
  if( as_written.startsWith( c_prefix ) || as_written.startsWith( c_devicePrefix ) )
    return as_written;

  const QString native = QDir::toNativeSeparators( QDir::cleanPath( QFileInfo( path ).absoluteFilePath() ) );
  if( native.startsWith( c_shareStart ) )
    return c_uncPrefix + native.mid( c_shareStart.size() );
  return c_prefix + native;
}
