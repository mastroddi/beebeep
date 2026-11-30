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

#ifndef MM_ICONIMAGEPROVIDER_H
#define MM_ICONIMAGEPROVIDER_H

#include "SystemSymbolRenderer.h"

#include <QMutex>
#include <QQuickImageProvider>
#include <QSet>

#include <memory>

/**
 * @class IconImageProvider
 * @brief Serves `image://icon/<name>/<color>` -- one of assets/icons/' monochrome SVG icons, recolored to `<color>`.
 *
 * The icon set is drawn as black strokes on transparent; Qt Quick
 * Controls' own `icon.color` already recolors that for any
 * Button/ToolButton/MenuItem. A plain `Image` has no such tinting of its
 * own, so this provider is what components/Icon.qml reads from: the SVG
 * rendered at the requested size, then every opaque pixel replaced with
 * the color via QPainter::CompositionMode_SourceIn.
 *
 * **Deliberately a QQuickImageProvider, not a shader/effect**: the same
 * "render in C++, hand QML a finished QImage" shape
 * UserAvatarImageProvider already uses, with no extra QML module (no
 * QtQuick.Effects) to package on mobile, and testable without a scene
 * graph. `<color>` arrives percent-encoded ("%230277bd" for "#0277bd") the
 * way Icon.qml builds it with encodeURIComponent(); an unknown `<name>` or
 * an unparsable `<color>` yields an empty image (logged), never a crash.
 *
 * **The system's own symbols first, where it has them** (iOS and macOS):
 * given a SystemSymbolRenderer, a name IconSystemNames maps is drawn by
 * the system (SF Symbols) and tinted the same way; a name it does not map,
 * or a symbol the running system lacks, keeps the SVG -- the second case
 * logged once per name, not once per frame.
 */
class IconImageProvider : public QQuickImageProvider
{
public:
  /** @param symbol_renderer The system's symbols, or null to draw every icon from its SVG. */
  explicit IconImageProvider( std::unique_ptr<SystemSymbolRenderer> symbol_renderer = nullptr );
  ~IconImageProvider() override;

  QImage requestImage( const QString& id, QSize* size, const QSize& requestedSize ) override;

private:
  /** The system's glyph for name at target_size, null when it has none (the miss logged once). */
  [[nodiscard]] QImage systemGlyph( const QString& name, const QSize& target_size );

  std::unique_ptr<SystemSymbolRenderer> mp_symbolRenderer;
  QMutex m_missesMutex; // requestImage() may run on the image loader's threads
  QSet<QString> m_loggedMisses;

};

#endif // MM_ICONIMAGEPROVIDER_H
