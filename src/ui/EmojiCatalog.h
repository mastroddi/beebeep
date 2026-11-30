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

#ifndef MM_EMOJICATALOG_H
#define MM_EMOJICATALOG_H

#include <QSet>
#include <QString>
#include <QVariantList>

/**
 * @class EmojiCatalog
 * @brief The compiled-in emoji catalog, read once: its categories for the picker, and whether a grapheme cluster is one of its emoji.
 *
 * The catalog is `assets/emoji/emoji-catalog.txt`, generated from
 * Unicode's own emoji-test.txt by `scripts/generate_emoji_catalog.py`:
 * fully-qualified emoji, no skin-tone variants.
 *
 * **Deliberately the catalog, not a code point property**: Qt exposes no
 * Emoji_Presentation or Extended_Pictographic, and a property test would
 * call "#", "1" or a bare U+2665 an emoji. The list matches the bundled
 * font's Unicode version, as the picker needs.
 *
 * **Deliberately in the interface, not in core**: the catalog is a resource
 * of the application, and its two readers -- the picker and the chat's
 * large emoji -- are both the interface's.
 */
class EmojiCatalog
{
public:
  /**
   * @brief Reads the catalog at catalog_file_path.
   *
   * A missing or unreadable catalog is logged and leaves everything empty:
   * no category, and no cluster is an emoji.
   * @param catalog_file_path A local or ":/" path to a catalog in emoji-catalog.txt's format.
   */
  explicit EmojiCatalog( const QString& catalog_file_path );

  /** @brief The catalog in its own order: one `{ key, emojis }` map per category, `key` stable (e.g. "smileys"), `emojis` a string list. */
  [[nodiscard]] const QVariantList& categories() const noexcept;
  /** @brief The Unicode Emoji version the catalog was generated from (its "!version" line, e.g. "17.0"), empty if it has none. */
  [[nodiscard]] const QString& version() const noexcept;
  /** @brief How many emoji the catalog holds. */
  [[nodiscard]] int size() const noexcept;
  /** @brief Whether emoji is exactly one catalog entry, as the picker offers it. */
  [[nodiscard]] bool contains( const QString& emoji ) const;

  /**
   * @brief Whether one grapheme cluster of a text is an emoji of the catalog, as a keyboard may type it.
   *
   * Skin-tone modifiers are left out of the comparison (the catalog has
   * none), and a sequence of several code points is also compared with
   * every U+FE0F removed on both sides (a keyboard may send its
   * minimally-qualified form). **A single code point never loses its
   * U+FE0F**: a bare U+2665 is the text heart, not the emoji.
   */
  [[nodiscard]] bool isEmojiCluster( QStringView cluster ) const;

private:
  void load( const QString& catalog_file_path );

  QString m_version;
  QVariantList m_categories;
  QSet<QString> m_emojis;
  QSet<QString> m_sequencesWithoutVariationSelector; /**< Every entry of more than one code point, U+FE0F removed. */
};

#endif // MM_EMOJICATALOG_H
