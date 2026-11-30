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


#ifndef MM_SCREENSHARETILECLASSIFIER_H
#define MM_SCREENSHARETILECLASSIFIER_H

#include "ScreenShareCodec.h"
#include "ScreenShareConfig.h"
#include "ScreenShareTileChoice.h"

#include <QHash>
#include <QImage>
#include <QPair>
#include <QRect>

/**
 * @class ScreenShareTileClassifier
 * @brief Chooses how one image tile goes to a viewer: indexed, WebP lossless or lossy, JPEG, PNG -- and encodes it.
 *
 * **Const and thread-safe**: it reads the capture, the config and the
 * encoder's memo, never writes them, so the tiles of one frame are
 * classified on several threads at once; what it encodes travels back in
 * the choice for the encoder to remember. The rule, to a viewer that reads
 * WebP (**lossless first**):
 *
 * * up to paletteColors colours -> the indexed format, cheaper to make
 *   than any WebP; a moving one only when no heavier than WebP lossy at the
 *   moving quality (a film's dark tiles fit a palette and cost more);
 * * any other -> WebP lossless, unless that weighs webpLossyRatio times
 *   WebP lossy at the moving quality or more (a photograph, a film): then
 *   WebP lossy at the moving quality, or the still one for a tile at rest,
 *   both refreshed to lossless once the tile stays. Past webpTrialColors
 *   colours the lossless trial is skipped: on the recordings it never won
 *   there, and it costs 1-2 ms a tile against 0.2-0.3 for WebP lossy;
 * * a refresh -> lossless, indexed or WebP;
 * * while the share shows a film, a moving tile of more than 256 colours
 *   goes WebP lossy without the trial: a film's tiles never win it, and
 *   it is the most of the encoder's time on one.
 *
 * To a viewer without WebP, as before it came: indexed, else JPEG at the
 * moving or the still quality (PNG for a viewer without JPEG).
 */
class ScreenShareTileClassifier
{
public:
  using MemoKey = QPair<quint64, quint16>;
  using Memo = QHash<MemoKey, QByteArray>;

  /**
   * @brief Reads frame, config and memo for as long as it lives: none of them may change meanwhile.
   * @param config The share's settings, borrowed.
   * @param frame The capture the tiles are cut from, borrowed.
   * @param memo Encodings remembered from earlier frames, borrowed and read only.
   * @param video The share shows a film (found, or "Optimize for video"): a moving tile of many colours goes lossy without the lossless trial.
   */
  ScreenShareTileClassifier( const ScreenShareConfig& config, const QImage& frame, const Memo& memo, bool video );

  /** @brief The memo's key of a tile of hash in codec at quality (or, for the indexed format, its colour limit). */
  [[nodiscard]] static MemoKey memoKey( quint64 hash, ScreenShareCodec codec, int quality_or_limit );

  /**
   * @brief The operation for the tile at rect, whose content hashes to hash, in a codec of codecs.
   * @param rect The tile, in the capture's pixels.
   * @param hash The tile's content hash: the memo's key, so equal content is encoded once.
   * @param codecs The viewer's decodable codecs (ScreenShareCodec bit mask), from its Ready.
   * @param moving The tile changes often: the moving qualities.
   * @param refresh The tile is sent again to bring it to its best: lossless with WebP, the still quality without.
   */
  [[nodiscard]] ScreenShareTileChoice choose( const QRect& rect, quint64 hash, bool moving, bool refresh, quint32 codecs ) const;

private:
  /** @brief The bytes of the tile in codec at quality_or_limit, from the memo or encoded now (and noted in choice); empty when the indexed format refuses. */
  [[nodiscard]] QByteArray bytes( ScreenShareTileChoice& choice, const QRect& rect, quint64 hash, ScreenShareCodec codec, int quality_or_limit ) const;
  void chooseWebp( ScreenShareTileChoice& choice, const QRect& rect, quint64 hash, bool moving, bool refresh, const QByteArray& indexed ) const;
  /** @brief True when the tile at rect has more than limit colours, counting no further. */
  [[nodiscard]] bool isPastColors( const QRect& rect, int limit ) const;

  const ScreenShareConfig& m_config;
  const QImage& m_frame;
  const Memo& m_memo;
  bool m_video;
};

#endif // MM_SCREENSHARETILECLASSIFIER_H
