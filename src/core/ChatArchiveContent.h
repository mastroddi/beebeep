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

#ifndef MM_CHATARCHIVECONTENT_H
#define MM_CHATARCHIVECONTENT_H

#include <QByteArray>
#include <QMetaType>
#include <QString>
#include <QStringList>

/**
 * @class ChatArchiveContent
 * @brief The entries of one archive: each one message or system line as rich text, in order, stored as one encrypted blob.
 *
 * Each entry is HTML in the subset a Qt Quick `Text` reads, with the
 * ChatArchiveMarkup placeholders the viewer fills for the theme.
 *
 * **One blob, not a row per entry**: a chat of the old client held at most
 * 9000 lines, one or two megabytes, read and split in milliseconds, and a
 * list view lays out only what is on screen. A row per entry would pay only
 * for a search across every archive in SQL, which nothing needs.
 *
 * The bytes are persisted, so they follow the payload rules: `QDataStream`
 * pinned to `Qt_6_0`/big-endian, a leading format-version byte, fields only
 * appended, every field read only when the version that introduced it says
 * so, trailing bytes ignored; only a truncated stream fails.
 */
class ChatArchiveContent
{
public:
  ChatArchiveContent() = default;
  explicit ChatArchiveContent( const QStringList& entries );

  [[nodiscard]] inline const QStringList& entries() const noexcept { return m_entries; }
  [[nodiscard]] inline bool isEmpty() const noexcept { return m_entries.isEmpty(); }

  [[nodiscard]] QByteArray toByteArray() const;

  /**
   * @param bytes A content as toByteArray() wrote it; untrusted.
   * @param ok Set to false when the stream is truncated or carries no version byte.
   * @return The content; empty on failure.
   */
  [[nodiscard]] static ChatArchiveContent fromByteArray( const QByteArray& bytes, bool* ok = nullptr );

  /** @return The plain text of one entry, as a screen reader says it and a search matches it: tags removed, entities decoded, spaces simplified. */
  [[nodiscard]] static QString plainText( const QString& entry_html );

private:
  QStringList m_entries;
};

Q_DECLARE_METATYPE( ChatArchiveContent )

#endif // MM_CHATARCHIVECONTENT_H
