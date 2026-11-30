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


#ifndef MM_CHATTEXTFORMAT_H
#define MM_CHATTEXTFORMAT_H

#include <QByteArray>
#include <QJsonObject>
#include <QMetaType>
#include <QString>
#include <QStringList>

#include <optional>

/**
 * @struct ChatTextFormat
 * @brief How a chat message's text is meant to be read: as prose, or as source code shown as it is, in a language its sender may name.
 *
 * Plain data holder with its own wire form. **An attribute of the text,
 * never a message type of its own**: a reader that does not know it still
 * has the text, shown as prose -- the look is lost, never the message.
 * **Code is never read as prose**: no mention is looked for in it, no line
 * re-wrapped, no character changed but the line endings, which travel as LF
 * so that the code reads the same on every system (normalizedCode()).
 *
 * **Its own format byte**: the chat payload carries the block as one
 * length-prefixed byte array (empty for prose), so its fields grow here,
 * at the end, without another chat payload format.
 */
struct ChatTextFormat
{
  /** @brief How the text is read. **On the wire and persisted**: explicit values, append-only. */
  enum class Kind : quint8
  {
    Text = 0, /**< Prose: the chat's ordinary message. */
    Code = 1, /**< Source code, a configuration, a log: shown as it is, in a fixed-width font. */
    NumKinds
  };

  /** @brief The longest language name kept, in visible characters: a name ("Python", "C++", "bash"), never a description. */
  static constexpr int c_maxLanguageLength = 32;

  Kind kind{ Kind::Text };
  QString language; /**< The language the sender named, cleaned to one line; empty when not told. Only code has one. */

  /** @brief True for source code. */
  [[nodiscard]] bool isCode() const noexcept { return kind == Kind::Code; }
  [[nodiscard]] bool operator==( const ChatTextFormat& other ) const = default;

  /** @brief Code in language (cleaned as a peer's would be); language may be empty. */
  [[nodiscard]] static ChatTextFormat code( const QString& language = QString() );

  /** @brief The block's wire form, its own format byte first. Prose is never written: the payload carries an empty block for it. */
  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @brief A block from toByteArray()'s bytes -- a peer's, so the language is cleaned.
   *
   * Fails only on a truncated stream or a format below the first. **A kind
   * this reader does not know is prose**: the text is still there to read,
   * and a later kind is never a reason to lose the message. A later
   * format's trailing bytes are ignored.
   */
  [[nodiscard]] static ChatTextFormat fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /** @brief A stable lower-case name for kind, for the database's JSON and the console ("text", "code"). */
  [[nodiscard]] static QString kindName( Kind kind );

  /** @brief The kind kindName() names; nullopt for a name this build does not know. */
  [[nodiscard]] static std::optional<Kind> kindFromName( const QString& name );

  /** @brief The language as the sender's field gives it, cleaned as a peer's is: one line, at most c_maxLanguageLength visible characters. */
  [[nodiscard]] static QString cleanLanguage( const QString& language );

  /**
   * @brief The file extension a code in language is saved or sent with: "py" for Python, "cpp" for C++; "txt" for a language not known or not told.
   *
   * **Deliberately a fixed list** -- the common languages and every one
   * BeeBEEP itself is made of (knownLanguages()) -- matched without
   * case and by their usual extension too ("Python", "python", "py"):
   * a name the list does not hold is never turned into an extension of
   * its own -- a file named after a guess opens in the wrong program.
   */
  [[nodiscard]] static QString fileExtensionFor( const QString& language );

  /**
   * @brief The languages' names as the code screen offers them ("Python", "C++", "Qt UI", "Objective-C"), alphabetical.
   *
   * The same list fileExtensionFor() knows, so a language picked from it
   * always gets its own extension. **Offered, never required**: the field
   * stays free text, and the wire carries whatever name was written.
   */
  [[nodiscard]] static QStringList knownLanguages();

  /**
   * @brief The name knownLanguages() shows for language, matched as fileExtensionFor() matches ("py" and "python" give "Python"); empty for a name the list does not hold.
   *
   * What the code screen may remember of a language: only a name of the
   * list, never one typed freely -- nothing would let the person take a
   * typed one back.
   */
  [[nodiscard]] static QString knownLanguageName( const QString& language );

  /**
   * @brief text with every CRLF and every lone CR turned into LF; nothing else changed.
   *
   * **Only the line endings**: tabs, indentation, trailing blanks and empty
   * lines are what code is made of, and travel as written.
   */
  [[nodiscard]] static QString normalizedCode( const QString& text );
};

Q_DECLARE_METATYPE( ChatTextFormat )

#endif // MM_CHATTEXTFORMAT_H
