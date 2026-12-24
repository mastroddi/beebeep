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
#include "Random.h"

namespace
{

constexpr quint32 c_uuidFoldFactor = 31; // forUuid(): TextRules::fallbackName()'s own fold

/** The uuid's RFC 4122 bytes as one number, the same on every platform and run. */
quint32 foldOf( const QUuid& uuid )
{
  quint32 folded = 0;
  for( const char byte : uuid.toRfc4122() )
    folded = folded * c_uuidFoldFactor + static_cast<quint8>( byte );
  return folded;
}

} // anonymous namespace

namespace ColorPalette
{

const QStringList& all()
{
  // 50 survivors of the old ColorManager's 88-color list (see this
  // file's header comment) plus 70 newly generated colors, all
  // satisfying ColorContrast::isVisibleOnBothBackgrounds() (src/ui) --
  // verified for every entry by the tests. Grouped by hue below purely
  // for readability; order has no runtime meaning.

  static const QStringList colors = {
    // Grayscale / Achromatic
    "#606060", "#808080", "#A0A0A0",

    // Reds
    "#FF0000", "#FF4040", "#FF8080", "#C00000", "#C04040", "#C08080",
    "#D92121", "#A61919", "#F20028", "#D96262",

    // Oranges & Earth tones
    "#FF4000", "#FF8000", "#FF8040", "#C04000", "#C08000",
    "#C08040", "#804000", "#804040", "#D94F21", "#A65419", "#D98C21",
    "#D99362", "#A6614B",

    // Yellows & Olives
    "#808000", "#808040", "#408000", "#BFA939", "#A69A19",

    // Greens
    "#008000", "#00C000", "#40C000", "#97A64B", "#77A619", "#66BF39",
    "#5B8C2A", "#39BF39", "#25A619", "#56BF5F", "#2A8C3A", "#00A629",
    "#32A658", "#00BF50",

    // Teal / Cyans / Aquas
    "#008080", "#408080", "#39BF7C", "#008C52", "#00BF7F", "#1DBFA4",
    "#4BA697", "#39B4BF", "#00AFBF", "#00B6F2", "#62B1D9",

    // Blues
    "#0040C0", "#4040C0", "#0080C0", "#4080C0", "#8080C0", "#0000FF",
    "#0040FF", "#4040FF", "#0080FF", "#4080FF", "#8080FF", "#219BD9",
    "#155B8C", "#4DA6FF", "#1D60BF", "#6289D9", "#3F598C", "#2130D9",

    // Violets & Indigos
    "#804080", "#8000C0", "#8040C0", "#C000C0", "#C040C0", "#C080C0",
    "#4000FF", "#8000FF", "#8040FF", "#C000FF", "#C040FF", "#C080FF",
    "#6B62D9", "#614BA6", "#4F21D9", "#9362D9", "#6B19A6", "#9C24F2",
    "#A41DBF", "#81008C", "#9E4BA6",

    // Magentas, Pinks & Rose Reds
    "#FF00FF", "#FF40FF", "#E873FF", "#CF62D9", "#C921D9", "#F224E1",
    "#A6198E", "#F200CA", "#FF4DD2", "#D921AB", "#D90091", "#8C1565",
    "#D962B1", "#FF26B7", "#BF3993", "#BF0070", "#FF73C5", "#F2499D",
    "#FF0080", "#A64B78", "#A60045", "#D9216D", "#D90048", "#FF0055",
    "#FF4D6A"
  };

  return colors;
}

QString pickUnused( const QStringList& used_colors )
{
  QStringList candidates;
  for( const QString& color : all() )
  {
    if( !used_colors.contains( color, Qt::CaseInsensitive ) )
      candidates << color;
  }

  if( candidates.isEmpty() )
    candidates = all(); // every known color is already taken; a collision is unavoidable, not an error

  const int index = Random::number32( 0, candidates.size() - 1 );
  return candidates.at( index );
}

const QStringList& swatches()
{
  // Blue, teal, green, orange, red, violet.
  static const QStringList colors = { "#0080C0", "#008080", "#25A619", "#FF8000", "#D92121", "#8040C0" };
  return colors;
}

QString pickSwatch()
{
  return swatches().at( Random::number32( 0, static_cast<int>( swatches().size() ) - 1 ) );
}

QString forUuid( const QUuid& uuid )
{
  return all().at( static_cast<qsizetype>( foldOf( uuid ) % static_cast<quint32>( all().size() ) ) );
}

bool isGrey( const QString& color )
{
  return color.size() == 7 && color.startsWith( QLatin1Char( '#' ) ) && color.mid( 1, 2 ).compare( color.mid( 3, 2 ), Qt::CaseInsensitive ) == 0
         && color.mid( 3, 2 ).compare( color.mid( 5, 2 ), Qt::CaseInsensitive ) == 0;
}

QString neverGreyForUuid( const QUuid& uuid )
{
  const QString color = forUuid( uuid );
  if( !isGrey( color ) )
    return color;

  static const QStringList others = []()
  {
    QStringList colors = all();
    colors.removeIf( &isGrey );
    return colors;
  }();
  // The part of the fold forUuid() did not use: the remainder alone would give every grey the same few colours.
  const quint32 rest = foldOf( uuid ) / static_cast<quint32>( all().size() );
  return others.at( static_cast<qsizetype>( rest % static_cast<quint32>( others.size() ) ) );
}

} // namespace ColorPalette
