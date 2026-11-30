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


#ifndef MM_SCREENSHARECONFIG_H
#define MM_SCREENSHARECONFIG_H

#include <QString>
#include <QVariant>

#include <functional>

/**
 * @brief The screen share's numbers, `Plugins/net.beebeep.screenshare/<name>` each: the capture's, the encoder's, the pacing's, the viewer's and the timers'.
 *
 * A plain holder filled by fromSettings() from whatever answers a key (the
 * host's PluginHostInterface::setting(): the administrator's rc file, then
 * the user's ini), every number brought inside its bounds. The encoder's
 * classification (the palettes, what counts as moving, the cache) was set
 * by replaying real desktops recorded at 2560 x 1440; the other defaults
 * are first guesses.
 */
struct ScreenShareConfig
{
  /** @brief Answers one key of the plugin's own group, or the default given. */
  using Lookup = std::function<QVariant( const QString& key, const QVariant& default_value )>;

  // The capture (the sharer)
  int maxFramesPerSecond = 5;        ///< 1..30: the most captures a second, slowed further by the pacing
  int videoFramesPerSecond = 15;     ///< 1..30: the same while the share shows a film -- found by itself, or "Optimize for video" on; the capture itself is started at the higher of the two
  int videoTilesMin = 48;            ///< 1..10000: the moving tiles (a scroll's left out) that make a film
  int videoDetectSecs = 2;           ///< 1..60: how long they stay at videoTilesMin or more before the share counts as a film, and under it before it no longer does
  int maxEdgePixels = 2560;          ///< 640..8192: a screen whose longest edge is longer is scaled down once, before anything else
  QString captureBackend = QStringLiteral( "qt" ); ///< "qt", or "synthetic" -- a scripted test pattern, a Debug build's only
  QString syntheticPattern = QStringLiteral( "office" ); ///< the synthetic screen: "office" (a list scrolling, a photograph gliding, a caret) or "still" (a few colours, never changing)
  int syntheticWidth = 1280;         ///< 320..7680: the synthetic screen's size
  int syntheticHeight = 720;         ///< 240..4320

  // The encoder (the sharer)
  int tileSize = 64;                 ///< 16..256, a multiple of 16: the damage grid's and the cache's unit
  int lossyFramesPerSecond = 5;      ///< 1..30: an area changing this often or more is "moving" (JPEG at the moving quality); at the 5 frames a second of the default, a tile changing at every capture
  int jpegQualityMoving = 75;        ///< 10..100: a moving area's JPEG quality (4:2:0 up to 90)
  int jpegQualityStill = 92;         ///< 10..100: a still photographic area's (4:4:4 from 91: near lossless)
  int jpegQualityMin = 30;           ///< 10..100: the floor the moving quality is lowered to on a slow link
  int paletteColorsMoving = 256;     ///< 2..256: a moving tile with at most this many colours goes lossless
  int paletteColorsStill = 256;      ///< 2..256: the same for a still tile (anti-aliased text has more than 96: lossless, it costs less than JPEG)
  double webpLossyRatio = 4.0;       ///< 1..100: to a viewer that reads WebP, a tile goes WebP lossy only when WebP lossless weighs more than this many times WebP lossy at webpQualityMoving (a photograph, a film); else lossless
  int webpTrialColors = 1024;        ///< 257..4096: a tile of more colours goes WebP lossy without trying WebP lossless (a photograph: over the ratio, and lossless costs 1-2 ms a tile; coloured text stays under it)
  int webpQualityMoving = 75;        ///< 10..99: a moving tile's WebP lossy quality
  int webpQualityStill = 90;         ///< 10..99: a still tile's, until the refresh brings it to lossless
  int refreshDelayMsecs = 300;       ///< 50..10000: a tile sent lossy and unchanged this long is sent again at the still quality, on spare capacity
  int refreshTilesPerFrame = 16;     ///< 1..1024: the most tiles one refresh frame carries, chosen at random among those due
  int encodeThreads = 0;             ///< 0..64: the threads a frame's tiles are encoded on, the encoder's own included; 0 for the machine's cores, 1 for none beside it
  int encodeMemoBytes = 32 * 1024 * 1024; ///< 1048576..536870912: the encoded tiles kept for the next viewer that needs the same one (encode once, send to many)
  bool scrollDetection = true;       ///< a viewer in step with the previous capture is sent a scrolled band as one Copy, and only what the copy does not bring
  int scrollMinRows = 64;            ///< 16..1024: the fewest rows a scrolled band may have
  bool cacheEnabled = true;          ///< the sharer names cache slots (an LRU over the viewer's cacheBytes): 10 to 19 % fewer bytes on real screens

  // The pacing (the sharer)
  int framesInFlight = 2;            ///< 1..16: frames sent and not yet acknowledged, per viewer
  int maxBytesInFlight = 512 * 1024; ///< 16384..67108864: frame bytes sent and not yet acknowledged, per viewer; one frame always allowed
  int maxPartBytes = 64 * 1024;      ///< 4096..1048576: the size a frame is cut at, so chat never waits behind more than one part
  int maxViewers = 1;                ///< 1..64: who may watch one share at once (one in P1: a private chat)

  // The viewer
  int viewerCacheBytes = 64 * 1024 * 1024; ///< 0..536870912: the decoded tiles this side keeps for the sharer's CacheRef, told in its Ready

  // The timers
  int offerTimeoutSecs = 30;         ///< 5..300: the sharer waits this long for a viewer's Ready, the viewer as long for the Offer
  int silenceTimeoutSecs = 15;       ///< 3..300: the viewer ends the session after hearing nothing this long
  int keepAliveSecs = 2;             ///< 1..60: the sharer sends a keep-alive frame to a viewer it has sent nothing for this long
  int ackTimeoutSecs = 10;           ///< 2..120: a viewer that acknowledges nothing this long while frames wait gets a keyframe, and after as long again it is let go

  /** @brief Reads every number through lookup, clamped; an unknown captureBackend reads "qt". */
  [[nodiscard]] static ScreenShareConfig fromSettings( const Lookup& lookup );
};

#endif // MM_SCREENSHARECONFIG_H
