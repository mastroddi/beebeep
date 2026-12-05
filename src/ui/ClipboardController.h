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

#ifndef MM_CLIPBOARDCONTROLLER_H
#define MM_CLIPBOARDCONTROLLER_H

#include <QImage>
#include <QList>
#include <QObject>
#include <QString>
#include <QUrl>

class QMimeData;

/**
 * @class ClipboardController
 * @brief QML-facing wrapper around the OS clipboard (QGuiApplication::clipboard()).
 *
 * A thin QObject, same shape/composition-root wiring as AppController/
 * FileTransferController (constructed once in src/app/Main.cpp, exposed as a
 * context property) -- not a singleton, just the one process-wide OS
 * clipboard every QML screen shares, the same way there is only ever one
 * real system clipboard to begin with. Holds no state of its own; every
 * call is a direct pass-through to QGuiApplication::clipboard().
 *
 * Backs the Copia action (MessageBubble.qml's context menu writes here) and
 * the composer's paste -- Ctrl+V (Cmd+V) and the field's own "Paste" or
 * "Paste image" menu, which pasteKind() decides.
 */
class ClipboardController : public QObject
{
  Q_OBJECT

public:
  explicit ClipboardController( QObject* parent = nullptr );

  /** @brief Replaces the OS clipboard's text content. */
  Q_INVOKABLE void setText( const QString& text );

  /** @brief The OS clipboard's current text content, or empty if it holds no text (or something else entirely, e.g. an image). */
  [[nodiscard]] Q_INVOKABLE QString text() const;

  /** @brief Whether the OS clipboard currently holds any text, its URLs read as text included. */
  [[nodiscard]] Q_INVOKABLE bool hasText() const;

  /** @brief Whether the OS clipboard holds a picture Qt can read (QMimeData::hasImage()): what a screenshot tool or a browser's "Copy image" puts there. */
  [[nodiscard]] Q_INVOKABLE bool hasImage() const;
  /** @brief The OS clipboard's picture; a null image when it holds none or one in a format Qt cannot read. */
  [[nodiscard]] Q_INVOKABLE QImage image() const;

  /**
   * @brief Whether the OS clipboard holds files: one URL or more, every one a file on this computer -- a file copied in Explorer, Finder or a file manager.
   *
   * **Deliberately not a folder**: a chat sends files, and a copied folder
   * pastes its path as text, as it always did.
   */
  [[nodiscard]] Q_INVOKABLE bool hasFileUrls() const;
  /** @brief The files hasFileUrls() counts, in the clipboard's order; empty when it is false. */
  [[nodiscard]] Q_INVOKABLE QList<QUrl> fileUrls() const;

  /**
   * @brief What a paste into the composer pastes: "files", "image", "text", or empty for nothing.
   *
   * In this order: **files first** -- a file manager puts the file's path
   * or name beside it as text, and Finder its icon as a picture, so either
   * would win otherwise. Then **plain text**: **Deliberately text wins over
   * a picture** -- Word, a spreadsheet, a browser put both, the picture
   * being the selection drawn, and a person who copied words means the
   * words. **Unless the only text is HTML whose content is pictures** (a
   * browser's "Copy image" adds `<img src=...>`, no words): then the
   * picture. Last, URLs that are not files (a link) paste as text, which
   * QMimeData::text() makes of them.
   */
  [[nodiscard]] Q_INVOKABLE QString pasteKind() const;

private:
  /** @brief Whether mime_data holds plain text of its own, not its URLs written out. */
  [[nodiscard]] static bool hasPlainText( const QMimeData& mime_data );
  /** @brief Whether html shows pictures and no words: a browser's "Copy image". */
  [[nodiscard]] static bool htmlShowsOnlyPictures( const QString& html );

};

#endif // MM_CLIPBOARDCONTROLLER_H
