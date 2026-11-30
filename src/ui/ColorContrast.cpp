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

#include "ColorContrast.h"

#include <algorithm>
#include <cmath>

namespace
{

double srgbChannelToLinear( int channel_8bit )
{
  const double c = channel_8bit / 255.0;
  return c <= 0.03928 ? c / 12.92 : std::pow( ( c + 0.055 ) / 1.055, 2.4 );
}

} // anonymous namespace

namespace ColorContrast
{

double relativeLuminance( const QColor& color )
{
  const double r = srgbChannelToLinear( color.red() );
  const double g = srgbChannelToLinear( color.green() );
  const double b = srgbChannelToLinear( color.blue() );
  return 0.2126 * r + 0.7152 * g + 0.0722 * b;
}

double contrastRatio( double luminance_a, double luminance_b )
{
  const double lighter = std::max( luminance_a, luminance_b );
  const double darker = std::min( luminance_a, luminance_b );
  return ( lighter + 0.05 ) / ( darker + 0.05 );
}

bool isVisibleOnBothBackgrounds( const QString& hex_color )
{
  const QColor color( hex_color );
  if( !color.isValid() )
    return false;

  const double luminance = relativeLuminance( color );
  return contrastRatio( luminance, 1.0 ) >= c_minContrastRatio && contrastRatio( luminance, 0.0 ) >= c_minContrastRatio;
}

QColor legibleOn( const QColor& color, const QColor& background, double min_ratio )
{
  if( !color.isValid() || !background.isValid() )
    return color;
  const double background_luminance = relativeLuminance( background );
  if( contrastRatio( relativeLuminance( color ), background_luminance ) >= min_ratio )
    return color;

  const QColor hsl = color.toHsl();
  const float hue = hsl.hslHueF();
  const float saturation = hsl.hslSaturationF();
  const float alpha = hsl.alphaF();
  const bool towards_dark = background_luminance > 0.5;
  const auto with_lightness = [ hue, saturation, alpha ]( float lightness ) { return QColor::fromHslF( hue, saturation, lightness, alpha ).toRgb(); };

  // Contrast grows monotonically as the lightness moves away from the
  // background: a bisection finds the smallest move that reaches the ratio.
  float near = hsl.lightnessF();
  float far = towards_dark ? 0.0f : 1.0f;
  if( contrastRatio( relativeLuminance( with_lightness( far ) ), background_luminance ) < min_ratio )
    return with_lightness( far );
  for( int i = 0; i < 24; ++i )
  {
    const float middle = ( near + far ) / 2.0f;
    if( contrastRatio( relativeLuminance( with_lightness( middle ) ), background_luminance ) >= min_ratio )
      far = middle;
    else
      near = middle;
  }
  return with_lightness( far );
}

} // namespace ColorContrast
