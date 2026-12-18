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

#ifndef MM_CHATWEBADDRESS_H
#define MM_CHATWEBADDRESS_H

#include <QList>
#include <QString>
#include <QStringView>

/**
 * @class ChatWebAddress
 * @brief A web address written in a chat text: where it stands and the address it opens.
 *
 * Pure value, found by find(): the message model makes each one a link,
 * the text around it staying text. **What counts** (as WhatsApp and
 * Telegram Desktop): an address starting with "http://" or "https://",
 * or with "www." at the start of a word, which opens as "http://" plus
 * the text; it runs to the next space, line break or one of < > " and
 * needs a host. **Punctuation closing a sentence is not the address**:
 * a trailing . , ; : ! ? ' or ", and a ) ] } with no opening one inside
 * the address ("(see https://example.com/a)"), are left out; a balanced
 * bracket stays ("https://en.wikipedia.org/wiki/Bee_(disambiguation)").
 *
 * **Deliberately only the web**: a mail address, a file path or a
 * network share stay text -- opening them is not a click away a stranger
 * should be able to put in a message.
 */
class ChatWebAddress
{
public:
  /**
   * @brief An address at start, length units long, opening url.
   * @param start Where it starts in the text, in UTF-16 units.
   * @param length Its length in the text, in UTF-16 units.
   * @param url What it opens: the text itself, or "http://" before a "www." one.
   */
  ChatWebAddress( qsizetype start, qsizetype length, const QString& url );

  /** @brief Where the address starts in the text, in UTF-16 units. */
  [[nodiscard]] inline qsizetype start() const noexcept;

  /** @brief How long it is in the text, in UTF-16 units. */
  [[nodiscard]] inline qsizetype length() const noexcept;

  /** @brief Where it ends in the text: start() plus length(). */
  [[nodiscard]] inline qsizetype end() const noexcept;

  /** @brief The address it opens. */
  [[nodiscard]] inline const QString& url() const noexcept;

  /**
   * @brief Every web address text holds, in order, never overlapping.
   * @param text The text to look in.
   * @return The addresses; empty when there is none.
   */
  [[nodiscard]] static QList<ChatWebAddress> find( QStringView text );

  [[nodiscard]] bool operator==( const ChatWebAddress& other ) const noexcept = default;

private:
  qsizetype m_start;
  qsizetype m_length;
  QString m_url;
};

inline qsizetype ChatWebAddress::start() const noexcept { return m_start; }
inline qsizetype ChatWebAddress::length() const noexcept { return m_length; }
inline qsizetype ChatWebAddress::end() const noexcept { return m_start + m_length; }
inline const QString& ChatWebAddress::url() const noexcept { return m_url; }

#endif // MM_CHATWEBADDRESS_H
