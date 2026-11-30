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

#include "StartRefusalText.h"

#include <QRegularExpression>
#include <QStringList>

namespace
{

// Log's own line: "HH:mm:ss.zzz [LEVEL] category: text", or without a category for Qt's "default" one.
const QRegularExpression c_logLine( QStringLiteral( "^\\d{2}:\\d{2}:\\d{2}\\.\\d{3} \\[([A-Z ]{5})\\] (?:[\\w.]+: )?(.*)$" ) );

} // anonymous namespace

QString StartRefusalText::fromCapturedStderr( const QByteArray& captured, int max_lines )
{
  QStringList kept;
  const QStringList lines = QString::fromUtf8( captured ).split( QRegularExpression( QStringLiteral( "\\r?\\n" ) ) );
  for( const QString& line : lines )
  {
    if( line.trimmed().isEmpty() )
      continue;
    const QRegularExpressionMatch match = c_logLine.match( line );
    if( !match.hasMatch() )
    {
      kept.append( line.trimmed() );
      continue;
    }
    const QString level = match.captured( 1 ).trimmed();
    if( level == QLatin1String( "ERROR" ) || level == QLatin1String( "FATAL" ) )
      kept.append( match.captured( 2 ).trimmed() );
  }
  if( max_lines > 0 && kept.size() > max_lines )
    kept = kept.mid( kept.size() - max_lines );
  return kept.join( QLatin1Char( '\n' ) );
}
