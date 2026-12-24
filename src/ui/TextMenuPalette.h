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

#ifndef MM_TEXTMENUPALETTE_H
#define MM_TEXTMENUPALETTE_H

#include <QObject>

/**
 * @class TextMenuPalette
 * @brief The menu a text field opens under the right button (Cut, Copy, Paste), in the theme's colours after a change of it.
 *
 * That menu is the style's own, made by Qt for each field at its first
 * use. Qt hands a window's changed palette on to its popups only when the
 * window is an ApplicationWindow, and ours are Windows: a menu made before
 * the change kept the old colours, dark words on a dark ground.
 *
 * **Deliberately here and not at the fields**: a field written tomorrow is
 * covered, and the style's menu stays the style's. At each refresh() every
 * such menu of every window is given one role of its own again, its
 * window's: Qt then reads the window's whole palette anew. A menu not made
 * yet needs nothing: it is born with the palette in force.
 */
class TextMenuPalette : public QObject
{
  Q_OBJECT

public:
  explicit TextMenuPalette( QObject* parent = nullptr );

  /** @brief Refreshes them once the windows have the new palette: connected to ThemeController::darkChanged(). */
  void scheduleRefresh();

  /** @brief Every text field's menu made so far reads its window's palette again. @return How many. */
  int refresh() const;
};

#endif // MM_TEXTMENUPALETTE_H
