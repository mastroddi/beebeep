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


#ifndef MM_SCREENSHAREFRAMEPAYLOAD_H
#define MM_SCREENSHAREFRAMEPAYLOAD_H

#include "ScreenShareOperation.h"

#include <QByteArray>
#include <QList>

/**
 * @class ScreenShareFramePayload
 * @brief One part of one frame of the shared screen: its header and its drawing steps.
 *
 * `QDataStream` `Qt_6_0`, big-endian, a leading `quint8` format version
 * (1), framed by ScreenShareMessage::Frame and sent Fresh at
 * SendPriority::Media. The header: the frame's sequence, its flags, the
 * part's index, the stream's size, the pointer's position (-1, -1 while
 * it is not on the shared screen). Then a `quint16` count of operations,
 * each a `quint8` kind, a `quint32` length and that many bytes of its own
 * fields -- **the length is what lets a viewer skip a kind it does not
 * know**, counted in skippedOperations().
 *
 * **Parts**: a frame larger than the sharer's part size goes as several,
 * partIndex 0, 1, ... the last flagged LastPart; an operation never spans
 * two parts. The viewer acks a frame once its last part is decoded.
 *
 * **Fields only grow**: a later format appends its own fields **after the
 * operations**, at the very end, and bumps the version; a reader reads
 * what it knows and ignores the rest -- an operation grows the same way,
 * inside its own length. Only a truncated payload fails, or an operation
 * whose known fields run past its own length.
 */
class ScreenShareFramePayload
{
public:
  /** @brief The format this code writes. */
  static constexpr quint8 c_formatVersion = 1;

  /** @brief The header's flags. Explicit bits: on the wire. */
  enum Flag : quint8
  {
    Keyframe = 0x01,          /**< The whole screen, the viewer's cache emptied first: after Ready, on a KeyframeRequest, at a size change. */
    LastPart = 0x02,          /**< The frame's last part: the viewer acks after decoding it. */
    KeepAlive = 0x04,         /**< Nothing changed: no operations, only the sign that the sharer is there (the pointer may have moved). */
    JpegTablesOmitted = 0x08  /**< Reserved: the JPEG images leave out the tables equal to this viewer's previous ones. Never set by v1; a v1 viewer that sees it asks for a keyframe. */
  };

  ScreenShareFramePayload() = default;

  [[nodiscard]] quint32 frameSeq() const noexcept { return m_frameSeq; }
  void setFrameSeq( quint32 frame_seq ) noexcept { m_frameSeq = frame_seq; }
  [[nodiscard]] quint8 flags() const noexcept { return m_flags; }
  void setFlags( quint8 flags ) noexcept { m_flags = flags; }
  [[nodiscard]] bool hasFlag( Flag flag ) const noexcept { return ( m_flags & flag ) != 0; }
  [[nodiscard]] quint16 partIndex() const noexcept { return m_partIndex; }
  void setPartIndex( quint16 part_index ) noexcept { m_partIndex = part_index; }
  [[nodiscard]] quint16 width() const noexcept { return m_width; }
  [[nodiscard]] quint16 height() const noexcept { return m_height; }
  void setSize( quint16 width, quint16 height ) noexcept { m_width = width; m_height = height; }

  /**
   * @brief The largest side a shared picture may have: three 4K screens side by side (11520) fit.
   *
   * **Deliberately a security limit, not a setting**: a viewer allocates
   * the sharer's size, and 65535 x 65535 is 17 GB. c_maxPicturePixels is the
   * real bound; this one keeps a thin, absurd strip out too.
   */
  static constexpr int c_maxPictureSide = 16384;
  /** @brief The most pixels a shared picture may have: an 8K screen with room, 8192 x 4608, about 151 MB as RGB32. */
  static constexpr qint64 c_maxPicturePixels = qint64( 8192 ) * 4608;
  /** @brief Whether a picture of width x height may be shown: neither side empty nor past c_maxPictureSide, the pixels within c_maxPicturePixels. */
  [[nodiscard]] static bool isPlausibleSize( int width, int height ) noexcept
  {
    return width > 0 && height > 0 && width <= c_maxPictureSide && height <= c_maxPictureSide
           && qint64( width ) * height <= c_maxPicturePixels;
  }
  /** @brief The pointer on the shared screen, in its pixels; -1, -1 while it is elsewhere. */
  [[nodiscard]] qint16 cursorX() const noexcept { return m_cursorX; }
  [[nodiscard]] qint16 cursorY() const noexcept { return m_cursorY; }
  void setCursor( qint16 x, qint16 y ) noexcept { m_cursorX = x; m_cursorY = y; }
  [[nodiscard]] const QList<ScreenShareOperation>& operations() const noexcept { return m_operations; }
  void setOperations( const QList<ScreenShareOperation>& operations ) { m_operations = operations; }
  void appendOperation( const ScreenShareOperation& operation ) { m_operations.append( operation ); }
  /** @brief How many operations of a kind this build does not know were skipped by fromByteArray(). */
  [[nodiscard]] int skippedOperations() const noexcept { return m_skippedOperations; }

  [[nodiscard]] QByteArray toByteArray() const;
  /** @brief The bytes one operation takes on the wire, kind and length included: what a sharer counts against its part size. */
  [[nodiscard]] static int encodedSize( const ScreenShareOperation& operation );
  /** @brief The bytes of the header and the operations' count: what a part costs before its first operation. */
  [[nodiscard]] static int headerSize();
  /**
   * @brief Reads a part from the sharer.
   * @param bytes The payload as received (format byte first); untrusted, a newer format's extra fields are ignored.
   * @param ok Set to false on a truncated payload or an operation whose fields run past its length.
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static ScreenShareFramePayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  quint32 m_frameSeq = 0;
  quint8 m_flags = 0;
  quint16 m_partIndex = 0;
  quint16 m_width = 0;
  quint16 m_height = 0;
  qint16 m_cursorX = -1;
  qint16 m_cursorY = -1;
  QList<ScreenShareOperation> m_operations;
  int m_skippedOperations = 0;
};

#endif // MM_SCREENSHAREFRAMEPAYLOAD_H
