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

#ifndef MM_INERTTEXTDOCUMENT_H
#define MM_INERTTEXTDOCUMENT_H

#include <QString>
#include <QTextDocument>
#include <QVariant>

/**
 * @class InertTextDocument
 * @brief A text document that opens nothing its HTML names: the one way HTML somebody else wrote is read here.
 *
 * Qt opens what a piece of HTML names while it reads it, before anything is
 * drawn: a `<link>`ed or `@import`ed style sheet, a table's `background`, a
 * `background-image`. A plain QTextDocument opens each as a file, on the main
 * thread: on Windows `file://host/...` can be another computer, and a device
 * that never ends is read for ever. Here every such request is answered at
 * once with nothing, whatever its address.
 *
 * **Deliberately also when only the words are wanted**:
 * QTextDocumentFragment::fromHtml() with no document given uses a plain one
 * of its own, which opens those files too. A test refuses any other reader of
 * HTML in the sources.
 */
class InertTextDocument final : public QTextDocument
{
public:
  using QTextDocument::QTextDocument;

  /** @brief The words of html as plain text, each picture one QChar::ObjectReplacementCharacter; nothing html names is opened. */
  [[nodiscard]] static QString plainText( const QString& html );

protected:
  /**
   * @brief Nothing, for any address: one transparent pixel for a picture, no bytes for the rest.
   *
   * **Deliberately a real picture, not an empty answer**: when a document's
   * pictures are laid out, Qt reads the file itself, by its name, if the
   * answer is no picture. And never a null QVariant: Qt would go on looking.
   */
  QVariant loadResource( int type, const QUrl& name ) override;
};

#endif // MM_INERTTEXTDOCUMENT_H
