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

#ifndef MM_EMPTYTEXTFORMATFILTER_H
#define MM_EMPTYTEXTFORMATFILTER_H

#include <QObject>

class QEvent;

/**
 * @class EmptyTextFormatFilter
 * @brief Takes out of an input method event the text formats that cover no character, so a one-line field's cursor is never born at the origin.
 *
 * With the keyboard already up, a tap on another field makes UIKit clear
 * its marked text: Qt's iOS input context sends the newly focused field a
 * QInputMethodEvent with no preedit and one TextFormat attribute of length
 * 0, before the field's own focus event. QQuickTextInput applies that
 * format, which throws away its text layout's lines, and turns the cursor
 * visible before laying the text out again: the style's cursor delegate
 * is created there, placed at the empty rectangle of a layout with no
 * line -- (0,0), height 0 -- and nothing moves it later while the cursor
 * position stays where it is. The field takes the typing with no cursor
 * shown, for as long as it lives.
 *
 * **The one place** for every one-line field (TextField, SearchField,
 * ValueField and whatever comes): an application event filter, not a
 * cursor delegate of our own set on each field, which would replace the
 * platform's cursor and need every new field to remember it.
 * **Deliberately only that exact shape**: no preedit, at least one
 * TextFormat attribute and every one of them of length 0. Such a format
 * formats nothing, so the event sent again without it -- the commit
 * string, its replacement and every other attribute (Cursor, Selection)
 * kept as they were -- is the same edit; any other event passes
 * untouched, and the original is swallowed only when its copy was sent.
 * The copy itself is never looked at again.
 * **Deliberately iOS-only** (installed in the app under Q_OS_IOS): the
 * event before the focus is the iOS text responder's order. Android's
 * input methods, which compose in a preedit, and the desktop's never
 * reach this filter, so nothing of their composition can change.
 * A multi-line field (TextArea, QQuickTextEdit) lays its text out in a
 * document and was measured right with the same event.
 */
class EmptyTextFormatFilter : public QObject
{
  Q_OBJECT

public:
  /** @brief A filter to install on the application with QCoreApplication::installEventFilter(). */
  explicit EmptyTextFormatFilter( QObject* parent = nullptr );

  /** @brief How many input method events were sent again without their empty formats. */
  [[nodiscard]] int cleanedCount() const noexcept;

protected:
  bool eventFilter( QObject* watched, QEvent* event ) override;

private:
  int m_cleanedCount = 0;
  bool m_isResending = false;
};

#endif // MM_EMPTYTEXTFORMATFILTER_H
