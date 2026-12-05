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
#ifndef MM_LINKHELLOPAYLOAD_H
#define MM_LINKHELLOPAYLOAD_H

#include "HelloPayload.h"

#include <QByteArray>

/**
 * @class LinkHelloPayload
 * @brief What a TCP handshake message says beside its keys: the four wishes, the link id, the listen port and the run id, carried inside a Noise payload.
 *
 *     version 1 | flags 1 | link id 8 | listen port 2 | run id (QByteArray)
 *
 * **Each message fills what it is for** (Noise XX, three messages): the
 * dialer's first, in clear but bound by the handshake hash, the wishes and
 * the link id; the acceptor's, encrypted, the wishes, the link id echoed
 * and its run id; the dialer's last, encrypted, the wishes, its listen port
 * and its run id. A field a message does not fill is 0 or empty.
 * **The listen port and the run id never in clear**: the port a listener
 * could tie to one installation, the run id to one start of it.
 *
 * The flags are HelloPayload's own bits for the four wishes, as
 * BluetoothHelloPayload's. Grows by the rules of every payload: fields
 * appended, the version bumped, a reader taking what it knows and ignoring
 * the rest.
 */
class LinkHelloPayload
{
public:
  /** @brief The format this build writes. */
  static constexpr quint8 c_version = 1;

  LinkHelloPayload() = default;

  /** @brief The payload of intent: its four wishes, link id, listen port and run id. */
  explicit LinkHelloPayload( const HelloIntent& intent );

  /** @brief The intent it carries; opensHandshake is never set. */
  [[nodiscard]] inline const HelloIntent& intent() const noexcept;

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a payload written by this or a later build.
   * @param bytes The payload (untrusted, though authenticated by the handshake).
   * @param ok False for a truncated stream or a version 0.
   */
  [[nodiscard]] static LinkHelloPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  HelloIntent m_intent;
};

// Inline Functions
inline const HelloIntent& LinkHelloPayload::intent() const noexcept { return m_intent; }

#endif // MM_LINKHELLOPAYLOAD_H
