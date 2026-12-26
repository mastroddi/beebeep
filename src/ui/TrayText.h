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

#ifndef MM_TRAYTEXT_H
#define MM_TRAYTEXT_H

#include <QString>

/**
 * @brief The words BeeBEEP gives its tray icon where another program shows them: on a Linux desktop, over D-Bus.
 *
 * **A peer's words open no tag there**: Qt's own tray icon sends its
 * message to `org.freedesktop.Notifications` and its tooltip to the
 * desktop's panel as they are, and both may read markup: a link with the
 * words its sender chose, a picture fetched.
 */
namespace TrayText
{
/**
 * @brief text with `<` and `>` written as the quotation marks that look like them.
 *
 * **Never entities**: a tray that is no D-Bus one draws balloon and
 * tooltip by itself, in plain text, and would show them; which of the two
 * Qt took is not said. **An entity a peer typed is left as it is**: read
 * as markup it is the letter it names, never a tag, and in plain text it
 * is what was typed.
 */
[[nodiscard]] QString withoutMarkup( const QString& text );

/** @brief The tray icon's tooltip: "BeeBEEP", and line under it when there is one, without markup on a Linux desktop. */
[[nodiscard]] QString toolTip( const QString& line );
}

#endif // MM_TRAYTEXT_H
