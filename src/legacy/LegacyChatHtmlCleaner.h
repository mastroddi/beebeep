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

#ifndef MM_LEGACYCHATHTMLCLEANER_H
#define MM_LEGACYCHATHTMLCLEANER_H

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QString>
#include <QStringList>

/**
 * @brief Turns the text of an old 5.x saved chat into the entries of an archive: pure functions.
 *
 * **Entries, not lines**: the old text is pieces joined by `<br>`. A piece
 * whose visible text starts with a parenthesis holding a time
 * (`(yyyy-MM-dd hh:mm:ss)` or a translated form, after an important
 * message's `!!`) starts an entry; every other piece -- the next line of a multi-line message, an
 * image's thumbnail -- belongs to the entry before it, so the tags of an
 * entry balance and the viewer shows one entry per message. **The date is
 * not looked for as `yyyy-MM-dd`**: the old client let its translators
 * change the format (`dd-MM-yyyy`, year-month-day with CJK markers...) and the time could be
 * `h:mm:ss ap`.
 *
 * **An allowlist, not a denylist**: clean() keeps a few tags and
 * attributes and drops everything else -- a script, an event attribute, an
 * image loaded from elsewhere never survive -- while the links stay links.
 * The old program's own pictures become our icons or their text; a
 * thumbnail or a voice message the import copied points at its copy in
 * `beecache.db`; colours become ChatArchiveMarkup placeholders, so one
 * stored entry reads on every theme.
 */
namespace LegacyChatHtmlCleaner
{

/** @brief The colour the old client wrote dates and system lines in, unless its user changed it. */
inline constexpr QLatin1StringView c_defaultSystemColor( "#555555" );

/** @return The old text split into raw entries, in order, each still the old HTML. */
[[nodiscard]] QStringList splitEntries( const QString& text );

/** @return True if piece starts an entry: its visible text opens with a parenthesis holding a time. */
[[nodiscard]] bool startsEntry( const QString& piece );

/** @return The local date and time a raw entry starts with; invalid when the date cannot be read. */
[[nodiscard]] QDateTime entryTime( const QString& raw_entry );

/**
 * @return The colour the old client wrote this text's dates in (its
 * `ChatSystemTextColor`, `#555555` unless changed), as written; the default
 * when no dated line says.
 */
[[nodiscard]] QString systemColor( const QString& text );

/**
 * @return The local paths of the old cache files an entry shows: every
 * `<img>` with a local source and every `beevoicemessage:` link, cleaned
 * with QDir::cleanPath(). The caller decides which it may copy.
 */
[[nodiscard]] QStringList referencedLocalFiles( const QString& raw_entry );

/**
 * @brief One raw entry as archive HTML.
 * @param raw_entry The entry exactly as the old client stored it, HTML included.
 * @param copied_media The cache files the import copied: their local path (as referencedLocalFiles() gives it) -> their SHA-256.
 * @param system_color The text's systemColor(): that colour becomes the theme's own.
 */
[[nodiscard]] QString clean( const QString& raw_entry, const QHash<QString, QByteArray>& copied_media,
                             const QString& system_color = QString( c_defaultSystemColor ) );

/** @return The text an old emoticon picture stands for (its file name is its code points in hex: `1f603`, `1f468-200d-1f4bb`); empty when it is not one. */
[[nodiscard]] QString emoticonText( const QString& image_source );

} // namespace LegacyChatHtmlCleaner

#endif // MM_LEGACYCHATHTMLCLEANER_H
