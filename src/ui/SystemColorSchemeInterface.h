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

#ifndef MM_SYSTEMCOLORSCHEMEINTERFACE_H
#define MM_SYSTEMCOLORSCHEMEINTERFACE_H

#include <QObject>
#include <Qt>

/**
 * @class SystemColorSchemeInterface
 * @brief The OS's own light/dark setting as ThemeController needs it: a current value, a change signal, and the application's own request.
 *
 * Deliberately a small BeeBEEP-owned abstraction rather than a direct
 * ThemeController dependency on QStyleHints, a Qt class with no seam of
 * its own: QStyleHints cannot be constructed by anyone but
 * QGuiApplication, and its setColorScheme() (Qt 6.8, still so on 6.12)
 * only *requests* a scheme from the platform theme, which the offscreen
 * test platform ignores (colorScheme() stays Unknown and
 * colorSchemeChanged() never fires). StyleHintsColorScheme implements
 * this over the real QStyleHints; a test double flips the value at will.
 *
 * A QObject (not a plain interface plus an observer interface, the shape
 * VoiceRecorderBackendInterface uses) because the one thing to relay is
 * a signal, and a signal on the interface is exactly what the real
 * adapter forwards and the fake emits.
 */
class SystemColorSchemeInterface : public QObject
{
  Q_OBJECT

public:
  using QObject::QObject;

  /** @brief Light, Dark, or Unknown when the platform reports nothing (treated as light by the caller). */
  [[nodiscard]] virtual Qt::ColorScheme colorScheme() const = 0;

  /**
   * @brief Asks the platform to draw this application in scheme: Light or Dark pins it, Unknown follows the OS again.
   *
   * **Deliberately the application's choice told to Qt, not only to our
   * own palette**: a platform style may draw from the scheme Qt reports
   * and never from the palette (FluentWinUI3 picks its light or dark
   * images so, and the native window frame follows it too), so a dark
   * theme on an OS in light mode drew light controls under the dark
   * theme's text. While a scheme is pinned, colorScheme() reports it
   * instead of the OS's own; Unknown makes it the OS's again, which is
   * why the System mode asks for Unknown before reading it. A platform
   * may ignore the request (the offscreen one does).
   */
  virtual void requestColorScheme( Qt::ColorScheme scheme ) = 0;

signals:
  void colorSchemeChanged();

};

#endif // MM_SYSTEMCOLORSCHEMEINTERFACE_H
