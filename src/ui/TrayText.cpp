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

#include "TrayText.h"

QString TrayText::withoutMarkup( const QString& text )
{
  QString without_tags = text;
  without_tags.replace( QLatin1Char( '<' ), QChar( 0x2039 ) );
  without_tags.replace( QLatin1Char( '>' ), QChar( 0x203A ) );
  return without_tags;
}

QString TrayText::toolTip( const QString& line )
{
  if( line.isEmpty() )
    return QStringLiteral( "BeeBEEP" );
#if defined( Q_OS_LINUX )
  const QString shown_line = withoutMarkup( line );
#else
  const QString shown_line = line; // the system's own tooltip, plain text
#endif
  return QStringLiteral( "BeeBEEP\n%1" ).arg( shown_line );
}
