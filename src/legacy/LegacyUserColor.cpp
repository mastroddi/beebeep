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


#include "ColorPalette.h"
#include "LegacyUserColor.h"

#include <QStringList>

namespace
{

/** Black and white as a 5.x colour can be written: its "#rrggbb", the short form and the names (Core has no QColor). */
const QStringList c_blackOrWhite = { QStringLiteral( "#000000" ), QStringLiteral( "#000" ), QStringLiteral( "black" ),
                                     QStringLiteral( "#ffffff" ), QStringLiteral( "#fff" ), QStringLiteral( "white" ) };

}

namespace LegacyUserColor
{

bool isBlackOrWhite( const QString& legacy_color )
{
  return c_blackOrWhite.contains( legacy_color.trimmed().toLower() );
}

QString shown( const QString& legacy_color, const QUuid& user_uuid )
{
  const bool takes_ours = isBlackOrWhite( legacy_color ) || legacy_color.trimmed() == QLatin1String( ColorPalette::c_middleGrey );
  return takes_ours ? ColorPalette::neverGreyForUuid( user_uuid ) : legacy_color;
}

}
