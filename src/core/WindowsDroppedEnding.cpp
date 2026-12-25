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

#include "WindowsDroppedEnding.h"

#include <QStringList>

bool WindowsDroppedEnding::isIn( const QString& name )
{
  if( name == QLatin1StringView( "." ) || name == QLatin1StringView( ".." ) )
    return false;
  qsizetype end = name.size();
  while( end > 0 && ( name.at( end - 1 ) == QLatin1Char( '.' ) || name.at( end - 1 ) == QLatin1Char( ' ' ) ) )
    --end;
  const QStringView ending = QStringView( name ).sliced( end );
  return !ending.isEmpty() && ending != QLatin1StringView( " " );
}

bool WindowsDroppedEnding::isInPath( const QString& path )
{
  QString leaning = path;
  leaning.replace( QLatin1Char( '\\' ), QLatin1Char( '/' ) );
  bool is_share = leaning.startsWith( QLatin1StringView( "//" ) );
  for( const QLatin1StringView long_form : { QLatin1StringView( "//?/" ), QLatin1StringView( "//./" ) } )
  {
    if( !leaning.startsWith( long_form ) )
      continue;
    leaning.remove( 0, long_form.size() );
    is_share = leaning.startsWith( QLatin1StringView( "UNC/" ), Qt::CaseInsensitive );
    if( is_share )
      leaning.remove( 0, 4 );
  }

  const QStringList parts = leaning.split( QLatin1Char( '/' ), Qt::SkipEmptyParts );
  for( qsizetype i = is_share ? 1 : 0; i < parts.size(); ++i )
  {
    if( isIn( parts.at( i ) ) )
      return true;
  }
  return false;
}
