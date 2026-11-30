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

#ifndef MM_WIRETEXT_H
#define MM_WIRETEXT_H

#include <QByteArray>
#include <QString>

/**
 * @namespace WireText
 * @brief A text's bytes on the wire: UTF-8 or UTF-16 big-endian, whichever is shorter, the choice carried by one flag bit of the payload.
 *
 * **Deliberately both encodings, not UTF-8 alone**: UTF-8 spends one byte
 * on a Latin letter and three on a Chinese, Japanese or Korean one, UTF-16
 * two on either -- the sender encodes the text both ways and sends the
 * shorter, a tie going to UTF-8. The choice is the payload's flag bit,
 * never a byte of its own, so a Latin text costs exactly its UTF-8 bytes.
 *
 * **A malformed sequence never refuses the frame**: an invalid UTF-8 byte,
 * an odd UTF-16 byte count or a lone surrogate decodes as Qt decodes it,
 * with U+FFFD in its place -- the message keeps its other words.
 */
namespace WireText
{

/**
 * @brief The shorter of text's UTF-8 and UTF-16 big-endian bytes.
 * @param text The text to send.
 * @param is_utf16 Set to true when the bytes are UTF-16 big-endian, false when UTF-8; must not be null.
 * @return The bytes; empty for an empty or null text (then UTF-8).
 */
[[nodiscard]] QByteArray encode( const QString& text, bool* is_utf16 );

/**
 * @brief The text that encode() turned into bytes.
 * @param bytes A peer's bytes.
 * @param is_utf16 The payload's flag bit: true for UTF-16 big-endian, false for UTF-8.
 * @return The text, a malformed sequence replaced by U+FFFD; empty for empty bytes.
 */
[[nodiscard]] QString decode( const QByteArray& bytes, bool is_utf16 );

} // namespace WireText

#endif // MM_WIRETEXT_H
