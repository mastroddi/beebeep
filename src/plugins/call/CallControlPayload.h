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

#ifndef MM_CALLCONTROLPAYLOAD_H
#define MM_CALLCONTROLPAYLOAD_H

#include <QByteArray>
#include <QString>

/**
 * @class CallControlPayload
 * @brief The call plugin's own messages over the session's send(): the hello, mute, hold and the periodic statistics.
 *
 * `QDataStream` `Qt_6_0`, big-endian, a leading `quint8` format version
 * (1), then the kind and its fields. Media never rides here: it goes on
 * the live channel as AudioMediaFrame.
 *
 * **Fields only grow**: a later format appends at the end and bumps the
 * version; a reader reads every field it knows, gated by the version that
 * brought it, and ignores what follows. Only a truncated payload or a kind
 * past NumKinds fails.
 *
 * **Stats echoes what this side heard** -- the far end's frame
 * duration from its Hello (0: no Hello yet), its mute and its hold -- so
 * that a Hello, Mute or Hold lost on the way is noticed at the next Stats
 * and its current state sent again (CallSession).
 *
 * **Floor**, push-to-talk's turn to speak: taken or let go, and the
 * burst it is for.
 *
 * **Every receiver follows any frame duration**: it reads each frame's
 * duration from its packet, from 2.5 to 120 ms, and follows a change
 * mid-call. A sender changes its packet duration only once the peer's
 * Hello arrived: until then it keeps its starting duration.
 */
class CallControlPayload
{
public:
  /** @brief The format this code writes. */
  static constexpr quint8 c_formatVersion = 1;

  /** @brief What the payload says. Explicit values: on the wire. */
  enum class Kind : quint8
  {
    Hello = 0, /**< The codec and what this side takes: sent once when the call starts. */
    Mute = 1,  /**< This side's microphone is muted or not. */
    Hold = 2,  /**< This side put the call on hold or took it off. */
    Stats = 3, /**< What this side receives: loss, late, concealed, the jitter buffer's target -- every few seconds. */
    Floor = 4, /**< Push-to-talk: this side took the turn to speak or let it go. */
    NumKinds
  };

  CallControlPayload() = default;

  [[nodiscard]] Kind kind() const noexcept { return m_kind; }

  // Hello
  /** @brief "opus" today. */
  [[nodiscard]] const QString& codec() const noexcept { return m_codec; }
  /** @brief The frame duration this side sends, in milliseconds: the far end's jitter buffer counts in it. */
  [[nodiscard]] int frameMsecs() const noexcept { return m_frameMsecs; }
  /** @brief The processor this side runs ("pass-through", "webrtc-apm 2.1"): the far end may say "the other side has no echo cancellation". */
  [[nodiscard]] const QString& processor() const noexcept { return m_processor; }

  // Mute, Hold
  [[nodiscard]] bool isOn() const noexcept { return m_on; }

  // Floor
  /** @brief True when the burst begins, false when it ends. */
  [[nodiscard]] bool isTaken() const noexcept { return m_on; }
  /** @brief The sender's burst the floor is for: its voice messages carry the same id. */
  [[nodiscard]] quint16 burstId() const noexcept { return m_burstId; }

  // Stats
  [[nodiscard]] quint32 received() const noexcept { return m_received; }
  [[nodiscard]] quint32 lost() const noexcept { return m_lost; }
  [[nodiscard]] quint32 late() const noexcept { return m_late; }
  [[nodiscard]] quint32 concealed() const noexcept { return m_concealed; }
  [[nodiscard]] quint16 targetMsecs() const noexcept { return m_targetMsecs; }
  /** @brief The frame duration of the receiver's Hello as the sender of these Stats heard it; 0 when no Hello reached it. */
  [[nodiscard]] int heardFrameMsecs() const noexcept { return m_heardFrameMsecs; }
  /** @brief The receiver's mute as the sender of these Stats last heard it. */
  [[nodiscard]] bool heardMuted() const noexcept { return m_heardMuted; }
  /** @brief The receiver's hold as the sender of these Stats last heard it. */
  [[nodiscard]] bool heardOnHold() const noexcept { return m_heardOnHold; }

  [[nodiscard]] static CallControlPayload hello( const QString& codec, int frame_msecs, const QString& processor );
  [[nodiscard]] static CallControlPayload mute( bool on );
  [[nodiscard]] static CallControlPayload hold( bool on );
  [[nodiscard]] static CallControlPayload floor( bool taken, quint16 burst_id );
  [[nodiscard]] static CallControlPayload stats( quint32 received, quint32 lost, quint32 late, quint32 concealed, quint16 target_msecs );
  /** @brief Adds to a Stats what this side heard of the far end: its Hello's frame duration (0 for none), its mute, its hold. */
  [[nodiscard]] CallControlPayload withEcho( int heard_frame_msecs, bool heard_muted, bool heard_on_hold ) const;

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Reads a payload sent by the far end.
   * @param bytes The payload as received (format byte first); untrusted, a newer format's extra fields are ignored.
   * @param ok Set to false on a truncated payload or an unknown kind.
   * @return The payload; default-constructed on failure.
   */
  [[nodiscard]] static CallControlPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  Kind m_kind = Kind::Hello;
  QString m_codec;
  int m_frameMsecs = 0;
  QString m_processor;
  bool m_on = false;
  quint16 m_burstId = 0;
  quint32 m_received = 0;
  quint32 m_lost = 0;
  quint32 m_late = 0;
  quint32 m_concealed = 0;
  quint16 m_targetMsecs = 0;
  int m_heardFrameMsecs = 0;
  bool m_heardMuted = false;
  bool m_heardOnHold = false;
};

#endif // MM_CALLCONTROLPAYLOAD_H
