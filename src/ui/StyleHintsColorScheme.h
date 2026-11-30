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

#ifndef MM_STYLEHINTSCOLORSCHEME_H
#define MM_STYLEHINTSCOLORSCHEME_H

#include "SystemColorSchemeInterface.h"

/**
 * @class StyleHintsColorScheme
 * @brief The real SystemColorSchemeInterface: QGuiApplication's QStyleHints, colorSchemeChanged() forwarded as is.
 *
 * Requires a live QGuiApplication at construction (Main.cpp constructs it
 * well after one exists); without one, colorScheme() reports Unknown.
 */
class StyleHintsColorScheme : public SystemColorSchemeInterface
{
  Q_OBJECT

public:
  explicit StyleHintsColorScheme( QObject* parent = nullptr );

  [[nodiscard]] Qt::ColorScheme colorScheme() const override;
  /** @brief QStyleHints::setColorScheme( scheme ), on Android the system's own scheme first for Unknown; nothing without a live QGuiApplication. */
  void requestColorScheme( Qt::ColorScheme scheme ) override;

};

#endif // MM_STYLEHINTSCOLORSCHEME_H
