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


#include "ScreenShareConfig.h"

#include <algorithm>
#include <cmath>

namespace
{

int number( const ScreenShareConfig::Lookup& lookup, const char* key, int default_value, int lowest, int highest )
{
  bool ok = false;
  const int value = lookup( QLatin1String( key ), default_value ).toInt( &ok );
  return std::clamp( ok ? value : default_value, lowest, highest );
}

double ratio( const ScreenShareConfig::Lookup& lookup, const char* key, double default_value, double lowest, double highest )
{
  bool ok = false;
  const double value = lookup( QLatin1String( key ), default_value ).toDouble( &ok );
  return std::clamp( ok && std::isfinite( value ) ? value : default_value, lowest, highest );
}

bool flag( const ScreenShareConfig::Lookup& lookup, const char* key, bool default_value )
{
  const QString word = lookup( QLatin1String( key ), default_value ).toString().trimmed().toLower();
  if( word == QLatin1String( "true" ) || word == QLatin1String( "yes" ) || word == QLatin1String( "on" ) || word == QLatin1String( "1" ) )
    return true;
  if( word == QLatin1String( "false" ) || word == QLatin1String( "no" ) || word == QLatin1String( "off" ) || word == QLatin1String( "0" ) )
    return false;
  return default_value;
}

} // namespace

ScreenShareConfig ScreenShareConfig::fromSettings( const Lookup& lookup )
{
  ScreenShareConfig config;
  if( !lookup )
    return config;
  config.maxFramesPerSecond = number( lookup, "maxFramesPerSecond", config.maxFramesPerSecond, 1, 30 );
  config.videoFramesPerSecond = number( lookup, "videoFramesPerSecond", config.videoFramesPerSecond, 1, 30 );
  config.videoTilesMin = number( lookup, "videoTilesMin", config.videoTilesMin, 1, 10000 );
  config.videoDetectSecs = number( lookup, "videoDetectSecs", config.videoDetectSecs, 1, 60 );
  config.maxEdgePixels = number( lookup, "maxEdgePixels", config.maxEdgePixels, 640, 8192 );
  const QString backend = lookup( QStringLiteral( "captureBackend" ), config.captureBackend ).toString().trimmed().toLower();
  config.captureBackend = backend == QLatin1String( "synthetic" ) ? backend : QStringLiteral( "qt" );
  const QString pattern = lookup( QStringLiteral( "syntheticPattern" ), config.syntheticPattern ).toString().trimmed().toLower();
  config.syntheticPattern = pattern == QLatin1String( "still" ) ? pattern : QStringLiteral( "office" );
  config.syntheticWidth = number( lookup, "syntheticWidth", config.syntheticWidth, 320, 7680 );
  config.syntheticHeight = number( lookup, "syntheticHeight", config.syntheticHeight, 240, 4320 );

  // A multiple of 16: the JPEG blocks and the grid then never cut each other.
  config.tileSize = number( lookup, "tileSize", config.tileSize, 16, 256 ) / 16 * 16;
  config.lossyFramesPerSecond = number( lookup, "lossyFramesPerSecond", config.lossyFramesPerSecond, 1, 30 );
  config.jpegQualityMoving = number( lookup, "jpegQualityMoving", config.jpegQualityMoving, 10, 100 );
  config.jpegQualityStill = number( lookup, "jpegQualityStill", config.jpegQualityStill, 10, 100 );
  config.jpegQualityMin = number( lookup, "jpegQualityMin", config.jpegQualityMin, 10, 100 );
  config.jpegQualityMin = std::min( config.jpegQualityMin, config.jpegQualityMoving ); // a floor above the moving quality would raise it
  config.paletteColorsMoving = number( lookup, "paletteColorsMoving", config.paletteColorsMoving, 2, 256 );
  config.paletteColorsStill = number( lookup, "paletteColorsStill", config.paletteColorsStill, 2, 256 );
  config.webpLossyRatio = ratio( lookup, "webpLossyRatio", config.webpLossyRatio, 1.0, 100.0 );
  config.webpTrialColors = number( lookup, "webpTrialColors", config.webpTrialColors, 257, 4096 );
  config.webpQualityMoving = number( lookup, "webpQualityMoving", config.webpQualityMoving, 10, 99 ); // 100 is WebP lossless
  config.webpQualityStill = number( lookup, "webpQualityStill", config.webpQualityStill, 10, 99 );
  config.refreshDelayMsecs = number( lookup, "refreshDelayMsecs", config.refreshDelayMsecs, 50, 10000 );
  config.refreshTilesPerFrame = number( lookup, "refreshTilesPerFrame", config.refreshTilesPerFrame, 1, 1024 );
  config.encodeThreads = number( lookup, "encodeThreads", config.encodeThreads, 0, 64 );
  config.encodeMemoBytes = number( lookup, "encodeMemoBytes", config.encodeMemoBytes, 1048576, 536870912 );
  config.scrollDetection = flag( lookup, "scrollDetection", config.scrollDetection );
  config.scrollMinRows = number( lookup, "scrollMinRows", config.scrollMinRows, 16, 1024 );
  config.cacheEnabled = flag( lookup, "cacheEnabled", config.cacheEnabled );

  config.framesInFlight = number( lookup, "framesInFlight", config.framesInFlight, 1, 16 );
  config.maxBytesInFlight = number( lookup, "maxBytesInFlight", config.maxBytesInFlight, 16384, 67108864 );
  config.maxPartBytes = number( lookup, "maxPartBytes", config.maxPartBytes, 4096, 1048576 );
  config.maxViewers = number( lookup, "maxViewers", config.maxViewers, 1, 64 );

  config.viewerCacheBytes = number( lookup, "viewerCacheBytes", config.viewerCacheBytes, 0, 536870912 );

  config.offerTimeoutSecs = number( lookup, "offerTimeoutSecs", config.offerTimeoutSecs, 5, 300 );
  config.silenceTimeoutSecs = number( lookup, "silenceTimeoutSecs", config.silenceTimeoutSecs, 3, 300 );
  config.keepAliveSecs = number( lookup, "keepAliveSecs", config.keepAliveSecs, 1, 60 );
  // A viewer judges the sharer silent only well after its keep-alive is due.
  config.keepAliveSecs = std::min( config.keepAliveSecs, std::max( 1, config.silenceTimeoutSecs / 3 ) );
  config.ackTimeoutSecs = number( lookup, "ackTimeoutSecs", config.ackTimeoutSecs, 2, 120 );
  return config;
}
