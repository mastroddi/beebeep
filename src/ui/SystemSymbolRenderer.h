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

#ifndef MM_SYSTEMSYMBOLRENDERER_H
#define MM_SYSTEMSYMBOLRENDERER_H

#include <QImage>
#include <QSize>
#include <QString>

/**
 * @class SystemSymbolRenderer
 * @brief Draws one of the system's own symbols (SF Symbols on Apple) as a monochrome glyph, for IconImageProvider to tint.
 *
 * **Deliberately a small interface of our own**: the system's symbols are
 * reached through Objective-C (NSImage, UIImage), which no test on Linux or
 * Windows can call; IconImageProvider takes this instead, the real adapter
 * on Apple (AppleSymbolRenderer) and a fake in the tests.
 */
class SystemSymbolRenderer
{
public:
  virtual ~SystemSymbolRenderer() = default;

  /**
   * @brief The symbol called system_name, fitted and centred in an image of size pixels, its glyph opaque on transparent.
   * @return A null image when the system has no such symbol: the caller falls back to its own.
   */
  [[nodiscard]] virtual QImage render( const QString& system_name, const QSize& size ) const = 0;
};

#endif // MM_SYSTEMSYMBOLRENDERER_H
