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


#ifndef MM_SCREENSHARECONTROLPAYLOAD_H
#define MM_SCREENSHARECONTROLPAYLOAD_H

#include <QByteArray>
#include <QString>

/**
 * @class ScreenShareControlPayload
 * @brief The screen share's own control messages over the session's send(): offer, ready, frame ack, keyframe request, stop, pause.
 *
 * `QDataStream` `Qt_6_0`, big-endian, a leading `quint8` format version
 * (1), then the kind and its own fields. Framed by ScreenShareMessage::
 * Control. The session's start and end are the host's (the invitation, the
 * accept, PluginSessionControlPayload's End); these are what happens
 * inside it.
 *
 * **Fields only grow**: a later format appends to a kind's fields and
 * bumps the version; a reader reads every field it knows, gated by the
 * version that brought it, and ignores what follows. Only a truncated
 * payload or a kind past NumKinds fails.
 *
 * **The ack carries a byte offset** beside the frame's sequence: how many
 * frame bytes the viewer has decoded since the session began, so the
 * sharer counts what is in flight in bytes and not only in frames -- a
 * caret is 2 KB, an Alt-Tab 300 KB.
 *
 * **A new kind keeps the version**: a reader that does not know it fails
 * the payload, and the session drops and counts it -- a viewer of before
 * Pause simply sees a still picture.
 */
class ScreenShareControlPayload
{
public:
  /** @brief The format this code writes. */
  static constexpr quint8 c_formatVersion = 1;

  /** @brief What the payload says. Explicit values: on the wire. */
  enum class Kind : quint8
  {
    Offer = 0,           /**< Sharer to viewer, when the session starts: the stream's size and its title. */
    Ready = 1,           /**< Viewer to sharer: it watches -- the codecs it decodes, the cache it keeps. The first keyframe follows. */
    FrameAck = 2,        /**< Viewer to sharer: a frame fully decoded, and the stream's bytes decoded so far. */
    KeyframeRequest = 3, /**< Viewer to sharer: its picture cannot be trusted (a decode failure, a gap): the whole screen again, cache emptied. */
    Stop = 4,            /**< Either way, before the session ends or a viewer leaves: why. */
    Pause = 5,           /**< Sharer to viewer: its Pause switched on or off -- nothing of the screen leaves while on. */
    NumKinds
  };

  /** @brief Why a Stop. Explicit values: on the wire. */
  enum class StopReason : quint8
  {
    User = 0,          /**< The sharer stopped, or the viewer closed the window. */
    Timeout = 1,       /**< No Ready after the Offer, or the viewer heard nothing for too long. */
    CaptureFailed = 2, /**< The screen could not be captured (gone, the portal closed, the picker cancelled). */
    AckTimeout = 3,    /**< The viewer stopped acknowledging, even after a keyframe. */
    CaptureRefused = 4, /**< The sharer's system does not allow BeeBEEP to capture the screen: a permission not granted there (macOS' Screen Recording). */
    TooLarge = 5,       /**< Viewer to sharer: the offered or sent picture is past ScreenShareFramePayload::isPlausibleSize(); a reader before it reads a plain stop. */
    NumStopReasons
  };

  ScreenShareControlPayload() = default;

  [[nodiscard]] Kind kind() const noexcept { return m_kind; }

  // Offer
  [[nodiscard]] quint16 width() const noexcept { return m_width; }
  [[nodiscard]] quint16 height() const noexcept { return m_height; }
  /** @brief "Screen 1", a window's title: what the viewer's window says. */
  [[nodiscard]] const QString& title() const noexcept { return m_title; }
  // Ready
  /** @brief ScreenShareCodec bits the viewer decodes (screenShareCodecBit()). */
  [[nodiscard]] quint32 codecs() const noexcept { return m_codecs; }
  /** @brief The bytes of decoded tiles the viewer keeps for CacheRef: the sharer never names a slot past it. */
  [[nodiscard]] quint32 cacheBytes() const noexcept { return m_cacheBytes; }
  // FrameAck
  /** @brief The frame fully decoded. */
  [[nodiscard]] quint32 frameSeq() const noexcept { return m_frameSeq; }
  /** @brief The stream's frame bytes decoded since the session began. */
  [[nodiscard]] quint64 byteOffset() const noexcept { return m_byteOffset; }
  // Stop
  [[nodiscard]] StopReason reason() const noexcept { return m_reason; }
  // Pause
  [[nodiscard]] bool paused() const noexcept { return m_paused; }

  [[nodiscard]] static ScreenShareControlPayload offer( quint16 width, quint16 height, const QString& title );
  [[nodiscard]] static ScreenShareControlPayload ready( quint32 codecs, quint32 cache_bytes );
  [[nodiscard]] static ScreenShareControlPayload frameAck( quint32 frame_seq, quint64 byte_offset );
  [[nodiscard]] static ScreenShareControlPayload keyframeRequest();
  [[nodiscard]] static ScreenShareControlPayload stop( StopReason reason );
  [[nodiscard]] static ScreenShareControlPayload pause( bool paused );

  [[nodiscard]] QByteArray toByteArray() const;
  /**
   * @brief Reads a payload from the other side.
   * @param bytes The payload as received (format byte first); untrusted, a newer format's extra fields are ignored.
   * @param ok Set to false on a truncated payload or an unknown kind; a stop reason this build does not know reads as User.
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static ScreenShareControlPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  [[nodiscard]] bool operator==( const ScreenShareControlPayload& other ) const = default;

private:
  Kind m_kind = Kind::Offer;
  quint16 m_width = 0;
  quint16 m_height = 0;
  QString m_title;
  quint32 m_codecs = 0;
  quint32 m_cacheBytes = 0;
  quint32 m_frameSeq = 0;
  quint64 m_byteOffset = 0;
  StopReason m_reason = StopReason::User;
  bool m_paused = false;
};

#endif // MM_SCREENSHARECONTROLPAYLOAD_H
