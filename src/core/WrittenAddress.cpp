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


#include "WrittenAddress.h"

#include <QStringList>

#include <algorithm>

namespace WrittenAddress
{

QString withoutLeadingZeros( QStringView text )
{
  const auto is_digit = []( QChar c ) { return c >= u'0' && c <= u'9'; }; // never QChar::isDigit(): other scripts' digits are no address
  if( !std::ranges::all_of( text, [ &is_digit ]( QChar c ) { return c == u'.' || is_digit( c ); } ) )
    return text.toString();

  QStringList numbers;
  const QList<QStringView> parts = text.split( u'.' );
  for( QStringView part : parts )
  {
    while( part.size() > 1 && part.startsWith( u'0' ) )
      part = part.mid( 1 );
    numbers.append( part.toString() );
  }
  return numbers.join( QLatin1Char( '.' ) );
}

QHostAddress read( QStringView text )
{
  return QHostAddress( withoutLeadingZeros( text ) );
}

} // namespace WrittenAddress
