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

#ifndef MM_EMOJICONTROLLER_H
#define MM_EMOJICONTROLLER_H

#include "EmojiCatalog.h"

#include <QObject>
#include <QString>
#include <QStringList>
#include <QVariantList>

class QSettings;

/**
 * @class EmojiController
 * @brief Serves EmojiPicker.qml its emoji catalog, by category, the local user's recently picked emoji, and whether a message of emoji only is shown larger.
 *
 * Constructed once in src/app/Main.cpp and published as the "emojiController"
 * context property. The catalog is `assets/emoji/emoji-catalog.txt`,
 * generated from Unicode's own emoji-test.txt by
 * `scripts/generate_emoji_catalog.py` and compiled in.
 *
 * **Deliberately a compiled-in text catalog, not a Unicode property lookup
 * at runtime**: Qt has no API listing which emoji sequences exist, and the
 * list must match the bundled font's Unicode version exactly (every glyph
 * offered has to render), so it is pinned the same way the font is.
 *
 * **Deliberately no Core involvement**: the recent list and the large
 * emoji switch never leave this device, so they are read and written
 * straight through QSettings (`Emoji/Recent`, `Emoji/Large`), the
 * ThemeController shape. The chat's model reads the same catalog
 * (catalog()) and is told of the switch by largeEmojiChanged().
 */
class EmojiController : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QVariantList categories READ categories CONSTANT )
  Q_PROPERTY( QStringList recentEmojis READ recentEmojis NOTIFY recentEmojisChanged )
  Q_PROPERTY( bool largeEmoji READ largeEmoji WRITE setLargeEmoji NOTIFY largeEmojiChanged )

public:
  /** @brief How many emoji recentEmojis() keeps, newest first. */
  static constexpr int c_maxRecentEmojis = 32;

  /**
   * @brief Loads the catalog and the persisted recent list.
   *
   * A missing or unreadable catalog is logged and leaves categories()
   * empty; the recent list then keeps nothing either, since every recent
   * emoji must also be a catalog emoji.
   * @param settings This installation's own settings store, for the recent list; must outlive this controller.
   * @param catalog_file_path A local or ":/" path to a catalog in emoji-catalog.txt's format.
   * @param parent Owner; null for a parentless object.
   */
  explicit EmojiController( QSettings& settings, const QString& catalog_file_path = QStringLiteral( ":/emoji/emoji-catalog.txt" ), QObject* parent = nullptr );

  /** @brief The catalog in its own order: one `{ key, emojis }` map per category, `key` stable (e.g. "smileys"), `emojis` a string list. */
  [[nodiscard]] QVariantList categories() const;

  /** @brief The Unicode Emoji version the catalog was generated from (its "!version" line, e.g. "17.0"), empty if it has none. */
  [[nodiscard]] QString catalogVersion() const;

  /** @brief How many emoji the whole catalog holds. */
  [[nodiscard]] int emojiCount() const noexcept;

  /** @brief Whether emoji is exactly one catalog entry. */
  [[nodiscard]] Q_INVOKABLE bool containsEmoji( const QString& emoji ) const;

  /** @brief The catalog itself, for the chat's emoji-only test (EmojiOnlyText); lives as long as this controller. */
  [[nodiscard]] const EmojiCatalog& catalog() const noexcept;

  /** @brief The recently picked emoji, most recent first, at most c_maxRecentEmojis. */
  [[nodiscard]] QStringList recentEmojis() const;

  /**
   * @brief Moves emoji to the front of the recent list and persists it.
   *
   * **Only a catalog emoji is recorded**, anything else is ignored: the
   * recent row is drawn from the same catalog, so it can never show an
   * entry the font may not render.
   */
  Q_INVOKABLE void recordRecentEmoji( const QString& emoji );

  /** @brief Whether a message made only of emoji is shown larger (Telegram's "big emoji"); on by default. */
  [[nodiscard]] bool largeEmoji() const noexcept;
  /** @brief Sets largeEmoji() and persists it; nothing when it does not change. */
  void setLargeEmoji( bool large );

signals:
  void recentEmojisChanged();
  void largeEmojiChanged( bool large );

private:
  void loadRecentEmojis();

  QSettings& m_settings;
  EmojiCatalog m_catalog;
  QStringList m_recentEmojis;
  bool m_largeEmoji{ true };

};

#endif // MM_EMOJICONTROLLER_H
