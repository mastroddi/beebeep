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


#ifndef MM_CIRCLENAME_H
#define MM_CIRCLENAME_H

#include "CircleRefusal.h"

#include <QString>

/**
 * @class CircleName
 * @brief One circle's name: the spelling its owner wrote, and the key two names are compared by.
 *
 * A circle is a name, and people who share one see each other. The
 * name is cleaned like any single-line label (TextRules: controls and
 * invisible formatting dropped, white space collapsed and trimmed) and
 * then must be not empty, at most c_maxLength visible characters, made
 * only of the allowed characters and hold at least one letter or digit.
 *
 * **The allowed characters**: letters and decimal digits of every
 * script, with the marks their scripts attach to them (Hindi and Thai
 * vowels, Arabic vowel signs) and the two zero-width joiners some
 * scripts write inside words; the space; every currency sign; and
 * `- _ @ [ ] { } ( ) % & . : # * ! ' / +`, the typographic apostrophe a
 * phone keyboard types and the Japanese middle dot. A character is
 * judged on its NFKC form, so the full-width parentheses an East Asian
 * keyboard types are the plain ones. **No emoji and no comma**: a
 * circle's name is a word, and BeeBEEP 5 carries its workgroups as one
 * text joined by ", ", where a name with a comma would come out as two.
 *
 * **Every script**: the length counts visible characters (grapheme
 * clusters), never bytes, so a name in Chinese, Japanese, Korean or
 * Arabic has the same 32 as one in Latin letters, though each of its
 * characters takes two or three bytes on the wire.
 *
 * **Compared by key()**: the cleaned name in NFKC, the typographic
 * apostrophe as the plain one, case-folded -- so "Doctors", "DOCTORS"
 * and " doctors " are one circle, as are an Arabic letter and its
 * presentation form, or half-width and full-width katakana. Qt's case
 * folding is the simple one, character by character: the German sharp
 * s does not become "ss". What is shown and sent is text(), the
 * spelling its owner wrote.
 */
class CircleName
{
public:
  /** @brief A name's limit in visible characters. */
  static constexpr int c_maxLength = 32;
  /** @brief A name's hard cap in UTF-8 bytes, against a few visible characters made of endless combining marks. */
  static constexpr int c_maxUtf8Bytes = 256;
  /** @brief The visible characters fitted() keeps of a name too long, before `#` and its three-character suffix. */
  static constexpr int c_fittedPrefixLength = 28;

  /** @brief An invalid name: empty text and key. */
  CircleName() = default;

  /**
   * @brief Cleans text and checks it against the rules.
   * @param text What the user, the administrator or a peer wrote.
   * @param refusal Set to the reason the name was refused, or CircleRefusal::None.
   * @return The name, or an invalid one when refused.
   */
  [[nodiscard]] static CircleName fromText( const QString& text, CircleRefusal* refusal = nullptr );

  /** @brief Why fromText() would refuse text, or CircleRefusal::None. */
  [[nodiscard]] static CircleRefusal check( const QString& text );

  /**
   * @brief fromText() for a name that comes from outside -- the administrator's rc, a BeeBEEP 5 installation or peer: one too long is shortened, never refused for its length.
   *
   * Over c_maxLength visible characters (or c_maxUtf8Bytes), the name
   * keeps its first c_fittedPrefixLength characters, then `#` and three
   * letters or digits drawn from the hash of its whole key -- e.g.
   * "Amministrazione e contabilit#k3f". **Deliberately from the hash, never
   * a counter**: the same long name gives the same short one on every
   * machine and in any order, so two installations whose files list
   * different long names still agree on each, and an old peer sending
   * the whole name is matched; two long names alike in their first
   * characters differ in the suffix (one chance in 46656 that they do
   * not). Any other rule still refuses: an emoji, a comma, no letter.
   * Where a person types a name, fromText() is used instead, and a long
   * one is refused for that person to shorten.
   */
  [[nodiscard]] static CircleName fitted( const QString& text, CircleRefusal* refusal = nullptr );

  /** @brief The first character of text that is not allowed, as written, so that whoever typed it is told which; empty when none. */
  [[nodiscard]] static QString refusedCharacter( const QString& text );

  /** @brief The comparison key of text, cleaned as fromText() cleans it; empty for an empty name. */
  [[nodiscard]] static QString keyOf( const QString& text );

  /** @brief True unless default-constructed or refused. */
  [[nodiscard]] inline bool isValid() const noexcept { return !m_text.isEmpty(); }
  /** @brief The cleaned spelling its owner wrote: what is shown and sent. */
  [[nodiscard]] inline const QString& text() const noexcept { return m_text; }
  /** @brief The comparison key: text() in NFKC, case-folded. */
  [[nodiscard]] inline const QString& key() const noexcept { return m_key; }

  /** @brief Two names are one circle when their keys are equal, whatever their spelling. */
  [[nodiscard]] inline bool operator==( const CircleName& other ) const noexcept { return m_key == other.m_key; }

private:
  CircleName( const QString& text, const QString& key );

  QString m_text;
  QString m_key;
};

#endif // MM_CIRCLENAME_H
