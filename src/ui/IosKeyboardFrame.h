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

#ifndef MM_IOSKEYBOARDFRAME_H
#define MM_IOSKEYBOARDFRAME_H

#include <QObject>
#include <QRectF>

class QWindow;

/**
 * @class IosKeyboardFrame
 * @brief Where UIKit says the on-screen keyboard will end up, in the window's coordinates
 *
 * **Deliberately not QInputMethod::keyboardRectangle()**: Qt's iOS plugin pans the root view to reveal the cursor and
 * gives that rectangle in the panned view's coordinates, so its y carries the pan, and it stays empty until the
 * keyboard has stopped moving. This frame is known when the keyboard starts to move and no pan changes it.
 *
 * **Deliberately Qt's pan is switched off, by a class name**: the pan starts from where the field was before the window
 * shrinks, and leaves a gap whenever the cursor comes within 20 points of the keyboard. Qt offers no switch, but it pans
 * only while its gesture recogniser (QIOSKeyboardListener) is on a window, so every focus window has it taken off and a
 * warning says so if it is not found: the keyboard then pans again, nothing else breaks. The recogniser was also how a
 * finger dragged down onto the keyboard closed it, so an own one does that here, on the same condition.
 */
class IosKeyboardFrame : public QObject
{
  Q_OBJECT
  Q_PROPERTY( QRectF rectangle READ rectangle NOTIFY rectangleChanged )

public:
  explicit IosKeyboardFrame( QObject* parent = nullptr );
  ~IosKeyboardFrame() override;

  [[nodiscard]] QRectF rectangle() const noexcept { return m_rectangle; }

signals:
  void rectangleChanged();

private:
  void adoptWindow( QWindow* focus_window );

  const void* mp_observer = nullptr;       ///< NSNotificationCenter's token, retained here.
  const void* mp_dismissGesture = nullptr; ///< The recogniser closing the keyboard, retained here.
  QRectF m_rectangle;
  bool m_warnedOfNoPanGesture = false;
};

#endif // MM_IOSKEYBOARDFRAME_H
