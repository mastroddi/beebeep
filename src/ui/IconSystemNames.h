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

#ifndef MM_ICONSYSTEMNAMES_H
#define MM_ICONSYSTEMNAMES_H

#include <QString>
#include <QStringList>

/**
 * @namespace IconSystemNames
 * @brief Our icon names (assets/icons/) and the SF Symbol that draws each on iOS and macOS.
 *
 * **Deliberately a table checked by eye, not a rule**: each pair was chosen
 * on a sheet of both glyphs side by side, for the same meaning, not the
 * nearest name. A name missing here keeps its Material SVG on Apple too:
 * the Bluetooth rune (Apple ships no symbol of it), the read receipt's
 * double tick (SF has none), the default chat's signal and BeeBEEP's own
 * logos.
 */
namespace IconSystemNames
{

/** @brief The SF Symbol for icon name, empty when Material draws it everywhere. */
[[nodiscard]] QString appleSymbolFor( const QString& name );

/** @brief Every icon name with an SF Symbol, for the tests. */
[[nodiscard]] QStringList namesWithAppleSymbol();

} // namespace IconSystemNames

#endif // MM_ICONSYSTEMNAMES_H
