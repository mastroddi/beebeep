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


#ifndef MM_SCREENSHAREFRAMING_H
#define MM_SCREENSHAREFRAMING_H

#include <QByteArray>

/**
 * @brief Which of the screen share's payloads a datum carries -- its first byte, before the payload's own version byte.
 *
 * The plugin's control messages and its frames ride the same session
 * send(), so the reader needs a discriminator it checks before choosing a
 * decoder, as PluginData does one level down. Explicit values, append-only,
 * sentinel: an unknown kind (a newer build's) is dropped and counted, the
 * session goes on.
 */
enum class ScreenShareMessage : quint8
{
  Control = 0, /**< A ScreenShareControlPayload: offer, ready, ack, keyframe request, stop. */
  Frame = 1,   /**< A ScreenShareFramePayload: one part of one frame of the shared screen. */
  NumMessages  /**< Sentinel one past the last real kind -- range check only, never sent. */
};

/** @brief The datum's bytes: the kind byte, then the payload's own bytes as they are. */
[[nodiscard]] QByteArray packScreenShareMessage( ScreenShareMessage kind, const QByteArray& payload_bytes );

/**
 * @brief Splits a datum back into its kind and its payload's bytes.
 * @param bytes The datum as received: the kind byte, then the payload; untrusted.
 * @param kind Receives the kind on success; left untouched on failure.
 * @param ok Optional, false on an empty datum or a kind this build does not know.
 * @return The payload's bytes after the kind byte; empty on failure.
 */
[[nodiscard]] QByteArray unpackScreenShareMessage( const QByteArray& bytes, ScreenShareMessage* kind, bool* ok = nullptr );

#endif // MM_SCREENSHAREFRAMING_H
