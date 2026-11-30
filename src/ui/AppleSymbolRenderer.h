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

#ifndef MM_APPLESYMBOLRENDERER_H
#define MM_APPLESYMBOLRENDERER_H

#include "SystemSymbolRenderer.h"

/**
 * @class AppleSymbolRenderer
 * @brief SystemSymbolRenderer on SF Symbols: NSImage on macOS, UIImage on iOS, asked from the system at draw time.
 *
 * **Deliberately asked, never shipped**: Apple's licence allows SF
 * Symbols in apps on its platforms and forbids bundling them, so each
 * glyph comes from the running system and a name it lacks (an older OS)
 * yields a null image, which IconImageProvider replaces with our SVG.
 *
 * The weight is medium, the nearest to our Material glyphs at 500; on iOS
 * one step heavier, semibold, while Bold Text is on, as the system's own
 * symbols are. The glyph is fitted inside the square with its aspect, so
 * a wide symbol (the ellipsis, the battery) is narrower than tall, never
 * cut.
 */
class AppleSymbolRenderer : public SystemSymbolRenderer
{
public:
  [[nodiscard]] QImage render( const QString& system_name, const QSize& size ) const override;
};

#endif // MM_APPLESYMBOLRENDERER_H
