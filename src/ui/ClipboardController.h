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

#include <QObject>
#include <QString>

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
 * the message input field's own "Paste" context menu (hasText() gates
 * whether that menu item is even offered).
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

  /** @brief Whether the OS clipboard currently holds any text -- gates the input field's own "Paste" context menu item. */
  [[nodiscard]] Q_INVOKABLE bool hasText() const;

};

#endif // MM_CLIPBOARDCONTROLLER_H
