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

#ifndef MM_MAILPROGRAM_H
#define MM_MAILPROGRAM_H

#include <functional>

/**
 * @namespace MailProgram
 * @brief Whether the system has a program to take a `mailto:` link: the one place that asks.
 */
namespace MailProgram
{

/** What Windows can be asked about the program of the `mailto` protocol. */
enum class Association
{
  Command,     /**< The command line of a desktop program. */
  PackagedApp, /**< The AppUserModelID of a packaged program. */
  ProgId       /**< The registered name: never proof of a program. */
};

/** True when Windows has an answer for that property. */
using AssociationAnswer = std::function<bool( Association )>;

/**
 * @brief Whether these answers mean a program takes the link: a command of its own, or a packaged application.
 *
 * The new Outlook has no command, so a command alone would say there is none.
 * The ProgID is no proof: a protocol registered with no program still has one, its own name.
 */
[[nodiscard]] bool takesMailto( const AssociationAnswer& answer );

/**
 * @brief False only where the system says that no program takes a `mailto:` link.
 *
 * **Deliberately asked before the link is opened, on Windows**: there
 * QDesktopServices::openUrl() can answer true with no program at all.
 * Elsewhere true: opening the link gives the system's own answer.
 */
[[nodiscard]] bool isAvailable();

} // namespace MailProgram

#endif // MM_MAILPROGRAM_H
