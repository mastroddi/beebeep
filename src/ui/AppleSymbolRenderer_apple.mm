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

#include "AppleSymbolRenderer.h"

#include <QtGlobal>

#if defined( Q_OS_IOS )
#import <UIKit/UIKit.h>
#else
#import <AppKit/AppKit.h>
#endif

namespace
{

/**
 * The point size a symbol is asked at, as a share of the square: SF
 * Symbols are drawn around a text line, so a glyph asked at the square's
 * size overflows it; at this share the common ones (bell, trash, gearshape)
 * fill the square about as our 24-pixel Material glyphs fill theirs.
 */
constexpr CGFloat c_pointSizeShare = 0.78;

/** A bitmap context on image's own pixels: QImage's ARGB32 premultiplied is BGRA, premultiplied first, little-endian. */
CGContextRef contextOn( QImage& image )
{
  CGColorSpaceRef color_space = CGColorSpaceCreateDeviceRGB();
  CGContextRef context = CGBitmapContextCreate( image.bits(), image.width(), image.height(), 8, image.bytesPerLine(), color_space,
                                                static_cast<uint32_t>( kCGImageAlphaPremultipliedFirst ) | static_cast<uint32_t>( kCGBitmapByteOrder32Little ) );
  CGColorSpaceRelease( color_space );
  return context;
}

/** The rect of a glyph of glyph_size fitted with its aspect, never enlarged, and centred in width x height pixels. */
CGRect fittedRect( CGSize glyph_size, int width, int height )
{
  if( glyph_size.width <= 0 || glyph_size.height <= 0 )
    return CGRectZero;
  const CGFloat scale = MIN( width / glyph_size.width, height / glyph_size.height );
  const CGFloat w = glyph_size.width * MIN( scale, 1.0 );
  const CGFloat h = glyph_size.height * MIN( scale, 1.0 );
  return CGRectMake( ( width - w ) / 2.0, ( height - h ) / 2.0, w, h );
}

} // anonymous namespace

QImage AppleSymbolRenderer::render( const QString& system_name, const QSize& size ) const
{
  if( system_name.isEmpty() || size.isEmpty() )
    return QImage();

  @autoreleasepool
  {
    const CGFloat point_size = MIN( size.width(), size.height() ) * c_pointSizeShare;
#if defined( Q_OS_IOS )
    const UIImageSymbolWeight weight = UIAccessibilityIsBoldTextEnabled() ? UIImageSymbolWeightSemibold : UIImageSymbolWeightMedium;
    UIImageSymbolConfiguration* configuration = [UIImageSymbolConfiguration configurationWithPointSize:point_size weight:weight];
    UIImage* symbol = [UIImage systemImageNamed:system_name.toNSString() withConfiguration:configuration];
    if( !symbol )
      return QImage();
    CGImageRef glyph = symbol.CGImage;
    const CGSize glyph_size = symbol.size;
#else
    NSImage* base = [NSImage imageWithSystemSymbolName:system_name.toNSString() accessibilityDescription:nil];
    if( !base )
      return QImage();
    NSImage* symbol = [base imageWithSymbolConfiguration:[NSImageSymbolConfiguration configurationWithPointSize:point_size weight:NSFontWeightMedium]];
    if( !symbol )
      return QImage();
    const CGSize glyph_size = symbol.size;
    NSRect proposed = NSMakeRect( 0, 0, glyph_size.width, glyph_size.height );
    CGImageRef glyph = [symbol CGImageForProposedRect:&proposed context:nil hints:nil];
#endif
    if( !glyph )
      return QImage();

    QImage image( size, QImage::Format_ARGB32_Premultiplied );
    image.fill( Qt::transparent );
    CGContextRef context = contextOn( image );
    if( !context )
      return QImage();
    // **No flip**: a bitmap context's first row in memory is the top of what it draws,
    // which is a QImage's first row too, so the glyph lands upright as it is.
    CGContextSetInterpolationQuality( context, kCGInterpolationHigh );
    CGContextDrawImage( context, fittedRect( glyph_size, size.width(), size.height() ), glyph );
    CGContextRelease( context );
    return image;
  }
}
