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


#ifndef MM_HANDSHAKEFRAME_H
#define MM_HANDSHAKEFRAME_H

#include "NoisePattern.h"

#include <QByteArray>

/**
 * @struct HandshakeFrame
 * @brief One handshake message as a Hello's data, on TCP and Bluetooth alike: what travels in clear before the Noise message.
 *
 *     format 1 | pattern 1 | message index 1 | Noise message
 *
 * format is c_format; a reader refuses any other (unreleased: no earlier
 * Hello is read). pattern is a NoisePattern, the index 1 to 3. The two
 * transports tell their handshakes apart by their prologues, never here.
 * **Deliberately three bytes in clear and nothing else**: what the
 * acceptor needs to pick its HandshakeState, all of it bound by the
 * prologue or the handshake hash.
 */
struct HandshakeFrame
{
  /** @brief The one format this build reads and writes. */
  static constexpr quint8 c_format = 2;
  /** @brief The bytes before the Noise message. */
  static constexpr qsizetype c_headerSize = 3;

  NoisePattern pattern{ NoisePattern::NumNoisePatterns };
  int messageIndex{ 0 };
  QByteArray noiseMessage;

  [[nodiscard]] QByteArray toByteArray() const;

  /** @brief The frame, or ok false for another format, a pattern out of range, an index other than 1-3 (2 for IK) or no Noise message. */
  [[nodiscard]] static HandshakeFrame fromByteArray( const QByteArray& bytes, bool* ok );
};

#endif // MM_HANDSHAKEFRAME_H
