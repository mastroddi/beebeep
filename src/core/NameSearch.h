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

#ifndef MM_NAMESEARCH_H
#define MM_NAMESEARCH_H

#include <QList>
#include <QString>
#include <QStringList>
#include <QStringView>

/**
 * @class NameSearch
 * @brief Whether a name is found by what the person typed in a list's search: the Users, the Chats, a recipient.
 *
 * Pure value: the text typed comes in, whether a name holds it comes out.
 * The one rule of every list searched by name, so a person, a chat and a
 * recipient are found the same way everywhere.
 *
 * - **Word by word, in any order**: the text typed is split at its blanks;
 *   each part must start a word of the name. The name's words are split at
 *   anything that is not a letter or a digit, so "Pedro" and "Ped" find
 *   "Antonio Pedro Gonz\u00E1lez P\u00E9rez", "pedro perez" and "perez
 *   antonio" too, and "ejim" finds "(PC-EJIMENEZ-W10)". As WhatsApp and
 *   Telegram do.
 * - **A part of c_anywhereMinLength characters or more may be anywhere in
 *   the name**, inside a word too ("jimenez" in "EJIMENEZ"): typed that
 *   far, it is a deliberate search, and it is what the lists found before.
 *   So is a part that begins with no letter or digit ("(pc").
 * - **Case and accents ignored**, on both sides (TextFold): "gonzalez"
 *   finds "Gonz\u00E1lez", "\u0441\u0435\u043C\u0435\u043D" finds
 *   "\u0421\u0435\u043C\u0451\u043D", "\u03BD\u03B9\u03BA\u03BF\u03C3" finds
 *   "\u039D\u03AF\u03BA\u03BF\u03C2". **Deliberately accepted**: a letter
 *   whose mark makes it another letter folds too -- the Ukrainian
 *   "\u0439" is found by "\u0438", as in Telegram.
 * - **Nothing typed finds every name**: a search not started hides nothing.
 */
class NameSearch
{
public:
  /** The shortest part, in code points as typed, that may match inside a word. */
  static constexpr qsizetype c_anywhereMinLength = 4;

  NameSearch() = default;

  /**
   * @brief Prepares a search for query.
   * @param query What the person typed; any blank separates two parts.
   */
  explicit NameSearch( const QString& query );

  /** @brief The text typed, trimmed. */
  [[nodiscard]] inline const QString& query() const noexcept;

  /** @brief Whether nothing is searched: then every name matches. */
  [[nodiscard]] inline bool isEmpty() const noexcept;

  /** @brief Whether name is found: every part typed starts one of its words, or a long one is anywhere in it. */
  [[nodiscard]] bool matches( QStringView name ) const;

private:
  struct Part
  {
    QString folded;
    bool mayBeInsideAWord{ false };
  };

  QString m_query;
  QList<Part> m_parts;
};

inline const QString& NameSearch::query() const noexcept { return m_query; }
inline bool NameSearch::isEmpty() const noexcept { return m_parts.isEmpty(); }

#endif // MM_NAMESEARCH_H
