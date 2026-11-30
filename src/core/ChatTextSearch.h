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

#ifndef MM_CHATTEXTSEARCH_H
#define MM_CHATTEXTSEARCH_H

#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringView>

#include <utility>

/**
 * @class ChatTextSearch
 * @brief What the search inside a chat looks for, and where a text holds it.
 *
 * Pure value: the text the person typed comes in, whether a message's
 * text, a file's name or a sender's name holds it comes out. The
 * background read of a chat's history decides with it, the message model
 * with the same rule on the rows it holds and to tint the words, so both
 * find exactly the same messages.
 *
 * **One phrase, as typed**: the text trimmed at both ends is looked for
 * whole, never word by word. **Ignoring case and accents**: both sides
 * are folded code point by code point -- decomposed (NFKD), their
 * combining marks dropped, case-folded -- so "perche" finds "Perch\u00E9"
 * and "strasse" finds "Stra\u00DFe". Each folded unit remembers the code
 * point it came from, so a match is given back as a range of the
 * original text, never of the folded one.
 *
 * **Deliberately at least c_minimumLength characters**: one or two
 * letters match most of a long history, and decrypting all of it for
 * them builds a list nobody walks. Characters are
 * counted as code points of what was typed, never as UTF-16 units (an
 * emoji is one) nor on the folded form (a sharp s folds to two letters).
 */
class ChatTextSearch
{
public:
  /** A match in a text: its start and its length, in the text's own UTF-16 units. */
  using Range = std::pair<qsizetype, qsizetype>;

  /** The shortest text searched, in code points once trimmed. */
  static constexpr qsizetype c_minimumLength = 3;

  ChatTextSearch() = default;

  /**
   * @brief Prepares a search for query.
   * @param query What the person typed; trimmed here.
   */
  explicit ChatTextSearch( const QString& query );

  /** @brief The text looked for, trimmed. */
  [[nodiscard]] inline const QString& query() const noexcept;

  /** @brief Whether the query is long enough to search at all: c_minimumLength characters, trimmed. */
  [[nodiscard]] inline bool isValid() const noexcept;

  /** @brief Whether text holds the query. Always false for a search that is not valid. */
  [[nodiscard]] bool matches( QStringView text ) const;

  /**
   * @brief Whether a message is found by its own content: its text, or the name of the file it carries.
   *
   * The sender's name is the caller's to add (a group's rule, decided
   * once per chat); a voice note's file name is never passed -- a name
   * BeeBEEP made up, the same for every recording.
   * @param text The message's text.
   * @param file_name The attached file's name, or empty.
   */
  [[nodiscard]] bool matchesMessage( QStringView text, QStringView file_name ) const;

  /**
   * @brief Every place text holds the query, in order, never overlapping.
   * @param text The text to look in.
   * @return The ranges in text's own units; empty when nothing matches or the search is not valid.
   */
  [[nodiscard]] QList<Range> ranges( QStringView text ) const;

  [[nodiscard]] bool operator==( const ChatTextSearch& other ) const noexcept { return m_query == other.m_query; }

private:
  QString m_query;
  QString m_foldedQuery;
};

inline const QString& ChatTextSearch::query() const noexcept { return m_query; }
inline bool ChatTextSearch::isValid() const noexcept { return !m_foldedQuery.isEmpty(); }

Q_DECLARE_METATYPE( ChatTextSearch )

#endif // MM_CHATTEXTSEARCH_H
