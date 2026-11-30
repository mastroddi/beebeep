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

#ifndef MM_AUDIOMEDIAFRAME_H
#define MM_AUDIOMEDIAFRAME_H

#include "AudioCodec.h"

#include <QByteArray>

/**
 * @class AudioMediaFrame
 * @brief One encoded voice frame as it crosses a frame channel: one prefix byte, then the codec's packet.
 *
 * The prefix, bit 7 first: format (3 bits, 0 today) | codec (3 bits,
 * AudioCodec) | on hold | muted. The packet is every byte after it: the
 * channel's plaintext already bounds it, so no length is sent. About 61
 * bytes at 24 kbit/s and 20 ms. The sequence and the time are the
 * channel's own, never repeated here.
 *
 * **A format or a codec this build does not know is read, not refused**:
 * fromByteArray() fails only on an empty frame, and isDecodable() says
 * whether this build may hand the packet to its decoder. The receiver
 * conceals what it cannot decode and the call goes on -- a newer sender's
 * codec never reaches the Opus decoder as noise. The mute and hold bits
 * are read with format 0 only: another format may give them another
 * meaning.
 *
 * **Deliberately in the audio library, not the call's**: the walkie-talkie
 * sends the same frames over another channel, and its flags join these.
 */
class AudioMediaFrame
{
public:
  /** @brief The format this code writes and reads: 3 bits. */
  static constexpr quint8 c_format = 0;

  /** @brief The sender's microphone is muted: the packet is silence, kept flowing for the far end's playout clock. */
  static constexpr quint8 c_flagMuted = 0x01;

  /** @brief The sender has put the conversation on hold: both directions are silent. */
  static constexpr quint8 c_flagOnHold = 0x02;

  AudioMediaFrame() = default;
  AudioMediaFrame( quint8 flags, const QByteArray& packet, AudioCodec codec = AudioCodec::Opus );

  /** @brief A frame from its prefix byte as received, and its packet: how a burst's payload, which sends the prefix once, gives each frame back. */
  [[nodiscard]] static AudioMediaFrame fromPrefix( quint8 prefix, const QByteArray& packet );

  /** @brief The prefix byte, as sent. */
  [[nodiscard]] quint8 prefix() const noexcept { return m_prefix; }

  /** @brief The format, 0-7: 3 bits of the prefix. */
  [[nodiscard]] quint8 format() const noexcept { return static_cast<quint8>( m_prefix >> 5 ); }

  /** @brief The codec's raw value, 0-7: past AudioCodec::NumAudioCodecs for a codec this build has no name for. */
  [[nodiscard]] quint8 codecValue() const noexcept { return static_cast<quint8>( ( m_prefix >> 2 ) & 0x07 ); }

  /** @brief Whether this build decodes the packet: format 0 and Opus. */
  [[nodiscard]] bool isDecodable() const noexcept { return format() == c_format && codecValue() == static_cast<quint8>( AudioCodec::Opus ); }

  [[nodiscard]] bool isMuted() const noexcept { return format() == c_format && ( m_prefix & c_flagMuted ) != 0; }
  [[nodiscard]] bool isOnHold() const noexcept { return format() == c_format && ( m_prefix & c_flagOnHold ) != 0; }

  /** @brief The codec's packet; empty in a default-constructed or failed frame, and possibly in a muted keepalive. */
  [[nodiscard]] const QByteArray& packet() const noexcept { return m_packet; }

  /** @brief The frame's bytes, as sent. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Reads a frame from bytes received from the far end.
   * @param bytes One whole plaintext: the prefix, then the packet; untrusted.
   * @param ok Set to false on an empty frame only.
   * @return The frame; default-constructed on failure.
   */
  [[nodiscard]] static AudioMediaFrame fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  quint8 m_prefix = 0;
  QByteArray m_packet;
};

#endif // MM_AUDIOMEDIAFRAME_H
