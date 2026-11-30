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


#ifndef MM_COMPACTTEXTPAYLOAD_H
#define MM_COMPACTTEXTPAYLOAD_H

#include <QByteArray>
#include <QString>

/**
 * @class CompactTextPayload
 * @brief A private chat message on a narrow link: CompactContentKind::Text, inside a Sealed or Signed envelope.
 *
 *     version 1 | message id 4 | sender's time 4 | text length 2 | UTF-8
 *
 * 11 bytes and the text. Fixed-width integers big-endian, the text raw after
 * its own 2-byte length -- never QDataStream's QString (a 4-byte length and
 * UTF-16). The message id is the sender's CompactMessageIdCounter, the time
 * epoch seconds to 2106, for display only.
 *
 * **Deliberately no text limit of its own beyond the length field**: the
 * composer bounds a text by the link it travels on; the receiver cleans it
 * as any other chat text.
 */
class CompactTextPayload
{
public:
  /** @brief The bytes the content adds before the text: version, message id, time, length. */
  static constexpr qsizetype c_overhead = 11;

  /** @brief The most UTF-8 bytes the length field can say. */
  static constexpr qsizetype c_maxTextBytes = 65535;

  CompactTextPayload() = default;
  CompactTextPayload( quint32 message_id, quint32 sent_at_secs, const QString& text );

  [[nodiscard]] inline quint32 messageId() const noexcept;
  [[nodiscard]] inline quint32 sentAtSecs() const noexcept;
  [[nodiscard]] inline const QString& text() const noexcept;

  /** @brief The content's bytes; empty when the text is over c_maxTextBytes in UTF-8. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief Decodes a content built by toByteArray(), by this or a newer build.
   * @param bytes The content's bytes (untrusted); trailing bytes are a newer build's fields, ignored.
   * @param ok Set to false only for a truncated stream.
   * @return The content; default-constructed on failure.
   */
  [[nodiscard]] static CompactTextPayload fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

private:
  quint32 m_messageId{ 0 };
  quint32 m_sentAtSecs{ 0 };
  QString m_text;
};

// Inline Functions
inline quint32 CompactTextPayload::messageId() const noexcept { return m_messageId; }
inline quint32 CompactTextPayload::sentAtSecs() const noexcept { return m_sentAtSecs; }
inline const QString& CompactTextPayload::text() const noexcept { return m_text; }

#endif // MM_COMPACTTEXTPAYLOAD_H
