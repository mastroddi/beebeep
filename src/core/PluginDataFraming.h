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


#ifndef MM_PLUGINDATAFRAMING_H
#define MM_PLUGINDATAFRAMING_H

#include <QByteArray>

/**
 * @brief Which payload a Message::Type::PluginData carries -- the first byte of its data(), before the payload's own version byte.
 *
 * Two payloads ride one type (one type, not a type per plugin), so the
 * reader needs a discriminator it checks *before* choosing a decoder.
 * The kind byte belongs to the framing; the version byte that follows it
 * belongs to the payload. Explicit values, append-only, sentinel: an
 * unknown kind (a newer build's) is dropped and counted, the connection
 * open, like any other decode failure.
 */
enum class PluginDataKind : quint8
{
  SessionControl = 0, /**< A PluginSessionControlPayload: start, end, ack -- what BeeBEEP itself acts on. */
  Data = 1,           /**< A PluginDataPayload: the plugin's own opaque bytes inside a session. */
  NumPluginDataKinds  /**< Sentinel one past the last real kind -- range check only, never sent. */
};

/**
 * @brief Frames one payload's bytes as the data() of a Message::Type::PluginData: the kind byte, then the bytes as they are.
 * @param kind Which payload follows.
 * @param payload_bytes The payload's own toByteArray(), version byte included.
 * @return The framed bytes, suitable for Message::setData().
 */
[[nodiscard]] QByteArray packPluginData( PluginDataKind kind, const QByteArray& payload_bytes );

/**
 * @brief Splits a Message::Type::PluginData's data() back into its kind and its payload's bytes.
 * @param bytes The message's data().
 * @param kind Output: the kind read, valid only when ok.
 * @param ok Optional output flag, false on an empty buffer or a kind this build does not know.
 * @return The payload's bytes after the kind byte; empty on failure.
 */
[[nodiscard]] QByteArray unpackPluginData( const QByteArray& bytes, PluginDataKind* kind, bool* ok = nullptr );

#endif // MM_PLUGINDATAFRAMING_H
